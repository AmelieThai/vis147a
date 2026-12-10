import fs from 'node:fs/promises';
import {constants} from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import {fileURLToPath, pathToFileURL} from 'node:url';

// This script is public source. Private input paths come only from environment
// variables; it performs no network requests and reads no credential files.
export const CHUNK_BYTES = 8 * 1024 * 1024;
const MAX_ASSET_BYTES = 25 * 1024 * 1024;
const MAX_ASSETS = 20_000;
const OUTPUT_NAME = '.private-worker-assets';
const PROJECT_ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const OUTPUT_ROOT = path.join(PROJECT_ROOT, OUTPUT_NAME);

class PreparationError extends Error {}
const hash = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const within = (candidate, base) => candidate === base || candidate.startsWith(base + path.sep);

function relativePath(value) {
  if (typeof value !== 'string' || !value || value.startsWith('/') || value.includes('\\') || value.includes('\0') || value.split('/').some(part => !part || part === '.' || part === '..')) {
    throw new PreparationError('An input contains an unsafe relative path.');
  }
  return value;
}

function mimeType(relative) {
  const types = {
    '.html': 'text/html; charset=utf-8', '.css': 'text/css; charset=utf-8',
    '.js': 'text/javascript; charset=utf-8', '.mjs': 'text/javascript; charset=utf-8',
    '.json': 'application/json; charset=utf-8', '.vlx': 'application/json; charset=utf-8',
    '.wasm': 'application/wasm', '.txt': 'text/plain; charset=utf-8', '.md': 'text/plain; charset=utf-8',
    '.svg': 'image/svg+xml', '.png': 'image/png', '.jpg': 'image/jpeg', '.jpeg': 'image/jpeg',
    '.gif': 'image/gif', '.webp': 'image/webp', '.ico': 'image/x-icon',
    '.pdf': 'application/pdf', '.mov': 'video/quicktime', '.mp4': 'video/mp4', '.m4v': 'video/mp4',
    '.webm': 'video/webm', '.mp3': 'audio/mpeg', '.wav': 'audio/wav', '.m4a': 'audio/mp4',
    '.ttf': 'font/ttf', '.otf': 'font/otf', '.woff': 'font/woff', '.woff2': 'font/woff2',
    '.zip': 'application/zip',
  };
  // Sketches, firmware, CAD/STL and unrecognized source formats are downloads.
  return types[path.extname(relative).toLowerCase()] || (path.basename(relative) === 'spinit' ? 'text/plain; charset=utf-8' : 'application/octet-stream');
}

async function directory(value, label) {
  if (!value) throw new PreparationError('Set ' + label + ' to a private input directory.');
  const resolved = await fs.realpath(value);
  if (!(await fs.stat(resolved)).isDirectory()) throw new PreparationError(label + ' must name a directory.');
  if (within(resolved, OUTPUT_ROOT) || within(OUTPUT_ROOT, resolved)) throw new PreparationError('Input directories must not overlap the fixed staging output.');
  return resolved;
}

async function walk(root) {
  const result = [];
  async function visit(directoryName) {
    const entries = await fs.readdir(directoryName, {withFileTypes: true});
    entries.sort((a, b) => a.name < b.name ? -1 : a.name > b.name ? 1 : 0);
    for (const entry of entries) {
      // Build intermediates, hidden files and dependency caches are not dossier
      // deliverables. In particular, 09/_build stays local to document authoring.
      if (entry.name.startsWith('.') || ['_build','node_modules','__pycache__'].includes(entry.name)) continue;
      const source = path.join(directoryName, entry.name);
      if (entry.isSymbolicLink()) throw new PreparationError('Symlinks are not allowed in private staging inputs.');
      if (entry.isDirectory()) await visit(source);
      else if (entry.isFile()) result.push({source, relative: relativePath(path.relative(root, source).split(path.sep).join('/'))});
      else throw new PreparationError('Only regular files and directories can be staged.');
    }
  }
  await visit(root);
  return result;
}

async function runtimeJson(root, filename) {
  const source = path.join(root, filename);
  const info = await fs.lstat(source);
  if (!info.isFile() || info.isSymbolicLink() || info.size >= MAX_ASSET_BYTES) throw new PreparationError('Runtime metadata must be a regular JSON file smaller than 25 MiB.');
  const bytes = await fs.readFile(source);
  try { return {bytes, value: JSON.parse(bytes.toString('utf8'))}; }
  catch { throw new PreparationError('Runtime metadata contains invalid JSON.'); }
}

async function resetOutput() {
  if (path.basename(OUTPUT_ROOT) !== OUTPUT_NAME || path.dirname(OUTPUT_ROOT) !== PROJECT_ROOT) throw new PreparationError('Refusing to overwrite an unexpected output directory.');
  if (await fs.realpath(path.dirname(OUTPUT_ROOT)) !== await fs.realpath(PROJECT_ROOT)) throw new PreparationError('The staging parent does not match the project directory.');
  try {
    const current = await fs.lstat(OUTPUT_ROOT);
    if (current.isSymbolicLink() || !current.isDirectory()) throw new PreparationError('The fixed output must be a real directory, not a symlink or file.');
  } catch (error) { if (error.code !== 'ENOENT') throw error; }
  await fs.rm(OUTPUT_ROOT, {recursive: true, force: true});
  await fs.mkdir(path.join(OUTPUT_ROOT, '__private', 'chunks'), {recursive: true, mode: 0o700});
}

export async function verifyFileSnapshot(handle,before,after,expectedSha256) {
  const contentStateChanged=(a,b)=>a.size!==b.size||a.mtimeNs!==b.mtimeNs||a.ino!==b.ino;
  const changed=()=>new PreparationError('An input changed during staging; freeze the source files and rerun.');
  if(contentStateChanged(before,after))throw changed();
  if(before.ctimeNs===after.ctimeNs)return false;
  // macOS/File Provider can update metadata while a file is first read. A
  // ctime-only change is accepted only after a second bounded read of the same
  // open file proves identical bytes and all post-read stats have settled.
  const digest=crypto.createHash('sha256');const size=Number(before.size);
  for(let offset=0;offset<size;offset+=CHUNK_BYTES){
    const bytes=Buffer.allocUnsafe(Math.min(CHUNK_BYTES,size-offset));let filled=0;
    while(filled<bytes.length){const {bytesRead}=await handle.read(bytes,filled,bytes.length-filled,offset+filled);if(!bytesRead)throw changed();filled+=bytesRead;}
    digest.update(bytes);
  }
  const verified=await handle.stat({bigint:true});
  if(contentStateChanged(after,verified)||after.ctimeNs!==verified.ctimeNs||digest.digest('hex')!==expectedSha256)throw changed();
  return true;
}

export async function prepareAssets(env = process.env) {
  const dataRoot = await directory(env.VIS147A_DATA_ROOT, 'VIS147A_DATA_ROOT');
  const runtimeRoot = await directory(env.VIS147A_RUNTIME_DATA, 'VIS147A_RUNTIME_DATA');
  const appRoot = await fs.realpath(path.join(PROJECT_ROOT, 'app'));
  const simulatorRoot = await fs.realpath(path.join(PROJECT_ROOT, 'vendor', 'velxio-dist'));
  const catalog = await runtimeJson(runtimeRoot, 'catalog.json');
  const originalPrecompiled = await runtimeJson(runtimeRoot, 'precompiled.json');
  if (!catalog.value || !Array.isArray(catalog.value.assignments)) throw new PreparationError('The runtime catalog must contain an assignments array.');
  if (!originalPrecompiled.value || Array.isArray(originalPrecompiled.value) || typeof originalPrecompiled.value !== 'object') throw new PreparationError('The precompiled index must be an object.');
  const precompiled = Object.create(null);
  for (const [fingerprint, sourceRow] of Object.entries(originalPrecompiled.value)) {
    if (!sourceRow || Array.isArray(sourceRow) || typeof sourceRow !== 'object') throw new PreparationError('A precompiled index row is invalid.');
    const row = {...sourceRow};
    row.hexRelative = relativePath(row.hexRelative);
    delete row.hexPath;
    precompiled[fingerprint] = row;
  }
  const precompiledBytes = Buffer.from(JSON.stringify(precompiled, null, 2) + '\n');
  if (precompiledBytes.length >= MAX_ASSET_BYTES) throw new PreparationError('The sanitized precompiled index exceeds the metadata limit.');

  const groups = [
    {prefix: '/vis147a/files/', files: await walk(dataRoot), kind: 'dossier'},
    {prefix: '/vis147a/ui/', files: await walk(appRoot), kind: 'application'},
    {prefix: '/vis147a/simulator/', files: await walk(simulatorRoot), kind: 'simulator'},
  ];
  let zipSource;
  if (env.VIS147A_PRIVATE_ZIP) {
    zipSource = await fs.realpath(env.VIS147A_PRIVATE_ZIP);
    const zipInfo = await fs.lstat(zipSource);
    if (!zipInfo.isFile() || within(zipSource, OUTPUT_ROOT)) throw new PreparationError('VIS147A_PRIVATE_ZIP must name an existing regular file outside the output.');
  }
  // Validate inputs before replacing the last successful staging directory.
  await resetOutput();
  const files = Object.create(null);
  const storedChunks = new Set();
  let logicalBytes = 0;
  let storedBytes = 0;
  let logicalFileCount = 0;
  let maxFileBytes = 0;
  let maxChunkBytes = 0;
  let metadataOnlyChangesRevalidated = 0;
  const categories = {dossier: 0, application: 0, simulator: 0, runtime: 0, download: 0};

  async function chunk(bytes) {
    if (bytes.length > CHUNK_BYTES || bytes.length >= MAX_ASSET_BYTES) throw new PreparationError('An output chunk exceeds its size limit.');
    const digest = hash(bytes);
    const chunkPath = '/__private/chunks/' + digest;
    if (!storedChunks.has(digest)) {
      if (storedChunks.size + 3 > MAX_ASSETS) throw new PreparationError('The prepared assets would exceed 20,000 files.');
      await fs.writeFile(path.join(OUTPUT_ROOT, '__private', 'chunks', digest), bytes, {flag: 'wx', mode: 0o600});
      storedChunks.add(digest);
      storedBytes += bytes.length;
      maxChunkBytes = Math.max(maxChunkBytes, bytes.length);
    }
    return {path: chunkPath, size: bytes.length};
  }
  function entry(logicalPath, value, kind) {
    if (Object.hasOwn(files, logicalPath)) throw new PreparationError('Two inputs resolve to the same logical file.');
    if (logicalFileCount >= MAX_ASSETS) throw new PreparationError('The logical file inventory exceeds 20,000 entries.');
    files[logicalPath] = value;
    logicalFileCount++;
    logicalBytes += value.size;
    maxFileBytes = Math.max(maxFileBytes, value.size);
    categories[kind]++;
  }
  async function stageBytes(logicalPath, bytes, kind) {
    const chunks = [];
    for (let offset = 0; offset < bytes.length; offset += CHUNK_BYTES) chunks.push(await chunk(bytes.subarray(offset, offset + CHUNK_BYTES)));
    entry(logicalPath, {size: bytes.length, contentType: mimeType(logicalPath), sha256: hash(bytes), chunks}, kind);
  }
  async function stageFile(logicalPath, source, kind) {
    const handle = await fs.open(source, constants.O_RDONLY | constants.O_NOFOLLOW);
    try {
      const before = await handle.stat({bigint: true});
      if (!before.isFile() || before.size > BigInt(Number.MAX_SAFE_INTEGER)) throw new PreparationError('An input is not a supported regular file.');
      const size = Number(before.size);
      const digest = crypto.createHash('sha256');
      const chunks = [];
      for (let offset = 0; offset < size; offset += CHUNK_BYTES) {
        const bytes = Buffer.allocUnsafe(Math.min(CHUNK_BYTES, size - offset));
        let filled = 0;
        while (filled < bytes.length) {
          const {bytesRead} = await handle.read(bytes, filled, bytes.length - filled, offset + filled);
          if (!bytesRead) throw new PreparationError('An input changed during staging; freeze the source files and rerun.');
          filled += bytesRead;
        }
        digest.update(bytes);
        chunks.push(await chunk(bytes));
      }
      const checksum=digest.digest('hex');
      const after = await handle.stat({bigint: true});
      if(await verifyFileSnapshot(handle,before,after,checksum))metadataOnlyChangesRevalidated++;
      entry(logicalPath, {size, contentType: mimeType(logicalPath), sha256: checksum, chunks}, kind);
    } finally { await handle.close(); }
  }

  for (const group of groups) for (const file of group.files) await stageFile(group.prefix + file.relative, file.source, group.kind);
  for (const row of Object.values(precompiled)) {
    const firmware = files['/vis147a/files/' + row.hexRelative];
    if (!firmware) throw new PreparationError('A precompiled firmware path is absent from the staged dossier.');
    if (typeof row.hexSha256 === 'string' && firmware.sha256 !== row.hexSha256) throw new PreparationError('Precompiled firmware does not match its recorded checksum.');
  }
  await stageBytes('/__runtime/catalog.json', catalog.bytes, 'runtime');
  await stageBytes('/__runtime/precompiled.json', precompiledBytes, 'runtime');
  if (zipSource) await stageFile('/vis147a/files/Downloads/VIS147A-complete-private.zip', zipSource, 'download');

  const manifest = Buffer.from(JSON.stringify({version: 1, files}, null, 2) + '\n');
  if (manifest.length >= MAX_ASSET_BYTES) throw new PreparationError('The private manifest exceeds the single-asset size limit.');
  const assetCount = storedChunks.size + 2;
  if (assetCount > MAX_ASSETS) throw new PreparationError('The prepared assets exceed 20,000 files.');
  const report = {
    version: 1, generatedAt: new Date().toISOString(),
    logicalFileCount, logicalBytes, categories,
    uniqueChunkCount: storedChunks.size, uniqueChunkBytes: storedBytes,
    deduplicatedBytes: logicalBytes - storedBytes,
    maxFileBytes, maxChunkBytes, chunkLimitBytes: CHUNK_BYTES,
    manifestBytes: manifest.length, manifestSha256: hash(manifest),
    assetCount, singleAssetLimitBytes: MAX_ASSET_BYTES, assetCountLimit: MAX_ASSETS,
    stagedAssetBytes: 0, optionalZipIncluded: Boolean(zipSource),
    metadataOnlyChangesRevalidated,
    previewAccessIncluded: false, originalFilesModified: false, networkAccessUsed: false,
    checks: {chunksWithin8MiB: maxChunkBytes <= CHUNK_BYTES, manifestWithin25MiB: manifest.length < MAX_ASSET_BYTES, assetsWithin20k: assetCount <= MAX_ASSETS, precompiledAbsoluteHexPathsRemoved: true},
  };
  let reportBytes;
  // Account for the small report itself without logging filenames or contents.
  for (let i = 0; i < 4; i++) {
    reportBytes = Buffer.from(JSON.stringify(report, null, 2) + '\n');
    const total = storedBytes + manifest.length + reportBytes.length;
    if (report.stagedAssetBytes === total) break;
    report.stagedAssetBytes = total;
  }
  reportBytes = Buffer.from(JSON.stringify(report, null, 2) + '\n');
  if (reportBytes.length >= MAX_ASSET_BYTES) throw new PreparationError('The private staging report exceeds its size limit.');
  await fs.writeFile(path.join(OUTPUT_ROOT, '__private', 'staging-report.json'), reportBytes, {mode: 0o600});
  // The manifest is written last, so an incomplete preparation is not usable.
  await fs.writeFile(path.join(OUTPUT_ROOT, '__private', 'manifest.json'), manifest, {mode: 0o600});
  return report;
}

if (process.argv[1] && pathToFileURL(path.resolve(process.argv[1])).href === import.meta.url) {
  try { console.log(JSON.stringify(await prepareAssets(), null, 2)); }
  catch (error) {
    const detail = error instanceof PreparationError ? error.message : 'File operation failed (' + (error.code || error.name || 'unknown') + ').';
    console.error('Private asset preparation failed: ' + detail);
    process.exitCode = 1;
  }
}
