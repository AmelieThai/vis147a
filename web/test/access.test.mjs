import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import crypto from 'node:crypto';
import {createServer,passwordHash,fingerprint} from '../server/app.mjs';

const fixture=await fs.mkdtemp(path.join(os.tmpdir(),'vis147a-access-'));
const data=path.join(fixture,'private');const runtime=path.join(fixture,'runtime');const app=path.join(fixture,'app');
await fs.mkdir(data);await fs.mkdir(runtime);await fs.mkdir(app);await fs.mkdir(path.join(fixture,'vendor/velxio-dist'),{recursive:true});
await fs.writeFile(path.join(data,'private.txt'),'PRIVATE DOSSIER BYTES');await fs.writeFile(path.join(fixture,'outside.txt'),'OUTSIDE SECRET');
const privateZip=path.join(fixture,'archive.zip');await fs.writeFile(privateZip,'PRIVATE ARCHIVE BYTES');
await fs.symlink(path.join(fixture,'outside.txt'),path.join(data,'escape.txt'));
await fs.writeFile(path.join(app,'portal.html'),'<h1>Authorized portal</h1>');await fs.writeFile(path.join(fixture,'vendor/velxio-dist/engine.wasm'),'PRIVATE WASM');
await fs.writeFile(path.join(fixture,'vendor/velxio-dist/index.html'),'<h1>SIMULATOR SHELL</h1>');
await fs.mkdir(path.join(fixture,'vendor/velxio-dist/wasm/ngspice-interactive'),{recursive:true});
await fs.writeFile(path.join(fixture,'vendor/velxio-dist/wasm/ngspice-interactive/spinit'),'set xspice_enabled\ncodemodel analog.cm\n');
const files=[{name:'Blink.ino',content:'void setup(){} void loop(){}'}];const hex=':00000001FF\n';const hexPath=path.join(data,'firmware.hex');await fs.writeFile(hexPath,hex);
await fs.writeFile(path.join(runtime,'precompiled.json'),JSON.stringify({[fingerprint(files)]:{hexPath,hexSha256:crypto.createHash('sha256').update(hex).digest('hex')}}));
await fs.writeFile(path.join(runtime,'catalog.json'),JSON.stringify({assignments:[{projects:[{url:'/vis147a/files/run.vlx',kind:'uno_simulation'},{url:'/vis147a/files/ref.vlx',kind:'physical_reference'}]}],runtime:{}}));
// Test-only password and secret. Production refuses access until different environment values are configured.
const password='test-fixture-password-only';const options={passwordHash:passwordHash(password),sessionSecret:crypto.randomBytes(40).toString('hex'),dataRoot:data,runtimeData:runtime,privateZip,root:fixture,secureCookies:false};
const servers=[];
async function start(overrides={}){const s=createServer({...options,...overrides});servers.push(s);await new Promise(r=>s.listen(0,'127.0.0.1',r));return'http://127.0.0.1:'+s.address().port;}
const base=await start();
async function signIn(url=base){const r=await fetch(url+'/vis147a/login',{method:'POST',headers:{Origin:url,'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({password}),redirect:'manual'});assert.equal(r.status,303);return r.headers.get('set-cookie');}
const setCookie=await signIn();const cookie=setCookie.split(';')[0];
async function get(route,init={}){return fetch(base+route,{...init,redirect:'manual'});}
async function post(route,input,extra={}){return get(route,{method:'POST',headers:{Cookie:cookie,Origin:base,'Content-Type':'application/json',...extra},body:JSON.stringify(input)});}

test('unconfigured deployment fails closed before serving any page or asset',async()=>{const url=await start({passwordHash:'',sessionSecret:''});for(const p of ['/vis147a','/vis147a/login','/vis147a/files/private.txt','/vis147a/simulator/engine.wasm']){const r=await fetch(url+p,{redirect:'manual'});assert.equal(r.status,503);assert(!String(await r.text()).includes('PRIVATE'));}});
test('all content classes require authorization, including direct asset/range/API URLs',async()=>{for(const p of ['/vis147a/files/private.txt','/vis147a/simulator/engine.wasm','/vis147a/ui/portal.html','/vis147a/api/catalog']){const r=await get(p,{headers:{Range:'bytes=0-6'}});assert.equal(r.status,401);assert(!String(await r.text()).includes('PRIVATE'));assert.match(r.headers.get('cache-control'),/no-store/);}});
test('extensionless ngspice initialization stays an asset and unknown paths never become SPA HTML',async()=>{const r=await get('/vis147a/simulator/wasm/ngspice-interactive/spinit',{headers:{Cookie:cookie}});assert.equal(r.status,200);assert.match(r.headers.get('content-type'),/^text\/plain/);assert.match(await r.text(),/^set xspice_enabled/);for(const p of ['/vis147a/simulator/wasm/missing','/vis147a/simulator/unrecognized','/vis147a/simulator-other'])assert.equal((await get(p,{headers:{Cookie:cookie}})).status,404);for(const p of ['/vis147a/simulator','/vis147a/simulator/','/vis147a/simulator/editor','/vis147a/simulator/editor/']){const shell=await get(p,{headers:{Cookie:cookie}});assert.equal(shell.status,200);assert.match(await shell.text(),/SIMULATOR SHELL/);}});
test('sign-in is same-origin and session cookie is HttpOnly, scoped and SameSite Strict',async()=>{assert.match(setCookie,/HttpOnly/);assert.match(setCookie,/SameSite=Strict/);assert.match(setCookie,/Path=\/vis147a/);const r=await get('/vis147a/login',{method:'POST',headers:{Origin:'https://attacker.invalid'},body:'password='+password});assert.equal(r.status,403);});
test('wrong password never returns private bytes',async()=>{const r=await get('/vis147a/login',{method:'POST',headers:{Origin:base},body:'password=wrong'});assert.equal(r.status,401);assert(!r.headers.get('set-cookie'));});
test('login page preserves browser same-origin provenance and still rejects opaque Origin',async()=>{const page=await get('/vis147a/login');assert.equal(page.headers.get('referrer-policy'),'same-origin');const r=await get('/vis147a/login',{method:'POST',headers:{Origin:'null'},body:'password='+password});assert.equal(r.status,403);});
test('tampered session and session signed under a different password are rejected',async()=>{const r=await get('/vis147a/files/private.txt',{headers:{Cookie:cookie+'x'}});assert.equal(r.status,401);const other=await start({passwordHash:passwordHash('different-test-password')});const out=await fetch(other+'/vis147a/files/private.txt',{headers:{Cookie:cookie}});assert.equal(out.status,401);});
test('authorized private asset supports a byte range without exposing outside paths',async()=>{const r=await get('/vis147a/files/private.txt',{headers:{Cookie:cookie,Range:'bytes=0-6'}});assert.equal(r.status,206);assert.equal(await r.text(),'PRIVATE');for(const p of ['/vis147a/files/%2e%2e%2foutside.txt','/vis147a/files/escape.txt'])assert.equal((await get(p,{headers:{Cookie:cookie}})).status,404);});
test('an explicitly configured private archive has the same authorization and range boundary',async()=>{const route='/vis147a/files/Downloads/VIS147A-complete-private.zip';assert.equal((await get(route)).status,401);const r=await get(route,{headers:{Cookie:cookie,Range:'bytes=0-6'}});assert.equal(r.status,206);assert.equal(await r.text(),'PRIVATE');assert.match(r.headers.get('content-disposition'),/^attachment/);const head=await get(route,{method:'HEAD',headers:{Cookie:cookie}});assert.equal(head.status,200);assert.equal(head.headers.get('content-length'),'21');assert.equal(await head.text(),'');});
test('state-changing endpoints reject missing or foreign Origin',async()=>{const r=await get('/vis147a/logout',{method:'POST',headers:{Cookie:cookie}});assert.equal(r.status,403);const out=await post('/vis147a/api/precompiled',{files,board:'arduino:avr:uno'},{Origin:'https://attacker.invalid'});assert.equal(out.status,403);});
test('exact-source Uno request receives the existing firmware, edits receive no substitute',async()=>{let r=await post('/vis147a/api/precompiled',{files,board:'arduino:avr:uno',project:'/vis147a/files/run.vlx'});let b=await r.json();assert.equal(b.result.success,true);assert.equal(b.result.hex_content,hex);r=await post('/vis147a/api/precompiled',{files:[{...files[0],content:files[0].content+'//edit'}],board:'arduino:avr:uno',project:'/vis147a/files/run.vlx'});assert.equal((await r.json()).result,null);});
test('reference-only and C3 projects never get a runnable Uno substitute',async()=>{for(const input of [{files,board:'arduino:avr:uno',project:'/vis147a/files/ref.vlx'},{files,board:'esp32:esp32:esp32c3'}]){const r=await post('/vis147a/api/precompiled',input);assert.equal((await r.json()).result.success,false);}});
test('firmware tampering fails closed',async()=>{await fs.writeFile(hexPath,'corrupt');const r=await post('/vis147a/api/precompiled',{files,board:'arduino:avr:uno'});assert.match((await r.json()).result.error,/integrity/);await fs.writeFile(hexPath,hex);});
test('physical upload APIs are not exposed and edited compilation reports its limitation',async()=>{assert.equal((await post('/vis147a/api/velxio/flash/upload',{})).status,403);assert.equal((await post('/vis147a/api/velxio/compile/start',{files,board_fqbn:'arduino:avr:uno'})).status,501);});
test('logout expires the browser cookie without returning a private response',async()=>{const r=await get('/vis147a/logout',{method:'POST',headers:{Cookie:cookie,Origin:base}});assert.equal(r.status,303);assert.match(r.headers.get('set-cookie'),/Max-Age=0/);});
test('production cookies require Secure',async()=>{const url=await start({secureCookies:true});const r=await fetch(url+'/vis147a/login',{method:'POST',headers:{Origin:url.replace('http:','https:')},body:'password='+password,redirect:'manual'});assert.equal(r.status,303);assert.match(r.headers.get('set-cookie'),/; Secure/);});
test.after(async()=>{for(const s of servers)await new Promise(r=>s.close(r));await fs.rm(fixture,{recursive:true,force:true});});
