import test from 'node:test';
import assert from 'node:assert/strict';
import http from 'node:http';
import {PrivateBlobStorage, blobKey, byteRange, StorageError} from '../server/blob-storage.mjs';
import {createServer, passwordHash} from '../server/app.mjs';

// All credentials and bytes below are test fixtures. The SDK is injected;
// these tests never load cloud credentials or contact Vercel Blob.
const fixtureToken = 'mock-storage-token-only';
const fixturePath = 'HW2/recording.MOV';

function streamFixture(body, {leaveOpen = false} = {}) {
  const bytes = typeof body === 'string' ? new TextEncoder().encode(body) : body;
  const tracking = {cancelled: false};
  const stream = new ReadableStream({
    start(controller) { controller.enqueue(bytes); if (!leaveOpen) controller.close(); },
    cancel() { tracking.cancelled = true; },
  });
  return {stream, tracking};
}

function fakeSdk({body = '0123456789', size = 10, contentRange, leaveOpen = false, getError, headError, missing = false} = {}) {
  const calls = {head: [], get: []};
  const upstream = streamFixture(body, {leaveOpen});
  const client = {
    async head(key, options) {
      calls.head.push({key, options});
      if (headError) throw headError;
      return {size, contentType: 'video/quicktime', etag: 'fixture-etag'};
    },
    async get(key, options) {
      calls.get.push({key, options});
      if (getError) throw getError;
      if (missing) return null;
      const headers = new Headers();
      if (contentRange !== undefined) headers.set('Content-Range', contentRange);
      return {statusCode: 200, stream: upstream.stream, headers, blob: {size, contentType: 'video/quicktime'}};
    },
  };
  return {client, calls, ...upstream};
}

function storage(sdk, options = {}) {
  return new PrivateBlobStorage({prefix: 'vis147a/fixture', token: fixtureToken, client: sdk.client, ...options});
}

async function hasStatus(operation, status) {
  await assert.rejects(operation, error => error instanceof StorageError && error.status === status);
}

async function start(server, t) {
  await new Promise((resolve, reject) => { server.once('error', reject); server.listen(0, '127.0.0.1', resolve); });
  t.after(async () => { server.closeAllConnections(); await new Promise(resolve => server.close(resolve)); });
  return 'http://127.0.0.1:' + server.address().port;
}

test('private file keys are opaque, deterministic and distinct from runtime paths', () => {
  const first = blobKey('vis147a/fixture', 'files', 'HW2/student recording.MOV');
  assert.match(first, /^vis147a\/fixture\/files\/[a-f0-9]{64}$/);
  assert(!first.includes('student') && !first.includes('MOV'));
  assert.equal(first, blobKey('vis147a/fixture', 'files', 'HW2/student recording.MOV'));
  assert.notEqual(first, blobKey('vis147a/fixture', 'files', 'HW3/student recording.MOV'));
  assert.equal(blobKey('vis147a/fixture', 'runtime', 'catalog.json'), 'vis147a/fixture/runtime/catalog.json');
});

test('invalid kinds and traversal are rejected before any SDK operation', async () => {
  const sdk = fakeSdk();
  const store = storage(sdk);
  for (const relative of ['../outside', 'a/../b', '/absolute', 'a//b', 'a/./b', 'a\\b', 'a\0b', '']) {
    await hasStatus(() => store.open('files', relative), 404);
  }
  await hasStatus(() => store.open('other-store', 'catalog.json'), 404);
  assert.throws(() => blobKey('../escape', 'files', 'recording.MOV'), StorageError);
  assert.equal(sdk.calls.head.length + sdk.calls.get.length, 0);
});

test('ordinary reads request private uncached storage and stream their bytes', async () => {
  const sdk = fakeSdk();
  const controller = new AbortController();
  const result = await storage(sdk).open('files', fixturePath, {signal: controller.signal});
  assert.equal(result.status, 200);
  assert.equal(await new Response(result.stream).text(), '0123456789');
  const options = sdk.calls.get[0].options;
  assert.equal(options.access, 'private');
  assert.equal(options.useCache, false);
  assert.equal(options.token, fixtureToken);
  assert.equal(options.abortSignal, controller.signal);
  assert.equal(options.headers?.Authorization, undefined);
  assert.equal(sdk.calls.head.length, 0);
});

test('OIDC mode does not inject an empty or replacement static token', async () => {
  const sdk = fakeSdk();
  const result = await storage(sdk, {token: undefined}).open('runtime', 'catalog.json');
  assert.equal(Object.hasOwn(sdk.calls.get[0].options, 'token'), false);
  await result.stream.cancel();
});

test('byte ranges normalize closed, open-ended, suffix and clipped requests', () => {
  for (const [input, start, end] of [['bytes=2-5', 2, 5], ['bytes=8-', 8, 9], ['bytes=-3', 7, 9], ['bytes=8-200', 8, 9], ['bytes=-200', 0, 9]]) {
    assert.deepEqual(byteRange(input, 10), {start, end, header: 'bytes=' + start + '-' + end, contentRange: 'bytes ' + start + '-' + end + '/10', length: end - start + 1});
  }
});

test('a normalized SDK status 200 becomes 206 only with the exact requested Content-Range', async () => {
  const sdk = fakeSdk({body: '2345', contentRange: 'bytes 2-5/10'});
  const result = await storage(sdk).open('files', fixturePath, {range: 'bytes=2-5'});
  assert.equal(result.status, 206);
  assert.equal(result.size, 10);
  assert.equal(result.length, 4);
  assert.equal(result.contentRange, 'bytes 2-5/10');
  assert.equal(await new Response(result.stream).text(), '2345');
  assert.deepEqual(sdk.calls.get[0].options.headers, {Range: 'bytes=2-5'});
});

test('open-ended and suffix requests fetch only their normalized range', async () => {
  for (const [request, normalized, responseRange, body] of [['bytes=8-', 'bytes=8-9', 'bytes 8-9/10', '89'], ['bytes=-3', 'bytes=7-9', 'bytes 7-9/10', '789']]) {
    const sdk = fakeSdk({body, contentRange: responseRange});
    const result = await storage(sdk).open('files', fixturePath, {range: request});
    assert.equal(result.status, 206);
    assert.equal(sdk.calls.get[0].options.headers.Range, normalized);
    assert.equal(await new Response(result.stream).text(), body);
  }
});

test('invalid, multiple and unsatisfiable ranges never initiate a content download', async () => {
  for (const range of ['bytes=10-', 'bytes=7-2', 'bytes=-0', 'bytes=-', 'items=1-3', 'bytes=0-1,4-5', 'bytes=9007199254740992-']) {
    const sdk = fakeSdk();
    await hasStatus(() => storage(sdk).open('files', fixturePath, {range}), 416);
    assert.equal(sdk.calls.get.length, 0, range);
  }
  const empty = fakeSdk({size: 0, body: ''});
  await hasStatus(() => storage(empty).open('files', fixturePath, {range: 'bytes=0-0'}), 416);
  assert.equal(empty.calls.get.length, 0);
});

test('ignored or incorrect upstream ranges cancel their streams and fail closed', async () => {
  for (const contentRange of [undefined, 'bytes 0-9/10', 'bytes 2-5/11']) {
    const sdk = fakeSdk({contentRange, leaveOpen: true});
    await hasStatus(() => storage(sdk).open('files', fixturePath, {range: 'bytes=2-5'}), 502);
    assert.equal(sdk.tracking.cancelled, true, String(contentRange));
  }
});

test('HEAD returns metadata without fetching a stream', async () => {
  const sdk = fakeSdk();
  const result = await storage(sdk).open('files', fixturePath, {head: true});
  assert.equal(result.status, 200);
  assert.equal(result.size, 10);
  assert.equal(result.length, 10);
  assert.equal(result.stream, null);
  assert.equal(sdk.calls.head.length, 1);
  assert.equal(sdk.calls.get.length, 0);
});

test('missing blobs map to 404 and backend errors to 503', async () => {
  await hasStatus(() => storage(fakeSdk({missing: true})).open('files', fixturePath), 404);
  const missing = new Error('upstream detail must stay private'); missing.name = 'BlobNotFoundError';
  await hasStatus(() => storage(fakeSdk({headError: missing})).open('files', fixturePath, {head: true}), 404);
  await hasStatus(() => storage(fakeSdk({getError: new Error('backend credentials or connection detail')})).open('files', fixturePath), 503);
  await hasStatus(() => storage(fakeSdk({headError: new Error('backend unavailable')})).open('files', fixturePath, {range: 'bytes=0-1'}), 503);
});

test('bounded text reading cancels oversized streams and releases its lock', async () => {
  const sdk = fakeSdk({body: 'oversized fixture', leaveOpen: true});
  await hasStatus(() => storage(sdk).text('files', 'source.ino', 4), 502);
  assert.equal(sdk.tracking.cancelled, true);
  assert.equal(sdk.stream.locked, false);
});

test('the JSON helper also cancels content beyond its metadata limit', async () => {
  const sdk = fakeSdk({body: new Uint8Array(9_000_000), leaveOpen: true});
  await hasStatus(() => storage(sdk).json('catalog.json'), 502);
  assert.equal(sdk.tracking.cancelled, true);
  assert.equal(sdk.stream.locked, false);
});

test('HTTP streaming preserves validated partial bytes without forwarding browser Authorization', async t => {
  const sdk = fakeSdk({body: '2345', contentRange: 'bytes 2-5/10'});
  const store = storage(sdk);
  const base = await start(http.createServer((req, res) => store.serve(req, res, fixturePath)), t);
  const response = await fetch(base + '/fixture', {headers: {Range: 'bytes=2-5', Authorization: 'Bearer browser-authorization-fixture'}});
  assert.equal(response.status, 206);
  assert.equal(response.headers.get('content-range'), 'bytes 2-5/10');
  assert.equal(response.headers.get('content-length'), '4');
  assert.equal(await response.text(), '2345');
  assert.equal(sdk.calls.get[0].options.token, fixtureToken);
  assert.equal(sdk.calls.get[0].options.headers.Authorization, undefined);
  assert(!JSON.stringify(sdk.calls.get[0].options).includes('browser-authorization-fixture'));
});

test('application authentication rejects file, range, catalog and HEAD requests before Blob calls', async t => {
  const calls = [];
  const fake = {
    async json(...args) { calls.push(['json', ...args]); return {assignments: [], runtime: {}}; },
    async text(...args) { calls.push(['text', ...args]); return 'not accessed'; },
    async serve(req, res) { calls.push(['serve']); res.end('PRIVATE FIXTURE'); },
  };
  const server = createServer({storage: 'blob', blobStorage: fake, passwordHash: passwordHash('mock-password-for-tests-only'), sessionSecret: 'mock-session-secret-for-tests-only-not-production', secureCookies: false});
  const base = await start(server, t);
  for (const [method, route, headers] of [['GET', '/vis147a/files/source.ino', {}], ['HEAD', '/vis147a/files/recording.MOV', {}], ['GET', '/vis147a/files/recording.MOV', {Range: 'bytes=0-1'}], ['GET', '/vis147a/api/catalog', {}]]) {
    const response = await fetch(base + route, {method, headers, redirect: 'manual'});
    assert.equal(response.status, 401, method + ' ' + route);
    assert(!String(await response.text()).includes('PRIVATE FIXTURE'));
  }
  assert.equal(calls.length, 0);
});
