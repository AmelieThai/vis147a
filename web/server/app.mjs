import http from 'node:http';
import crypto from 'node:crypto';
import fs from 'node:fs/promises';
import {createReadStream} from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {PrivateBlobStorage, safeRelative} from './blob-storage.mjs';

export const PROJECT_ROOT = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const PREFIX = '/vis147a';
const COOKIE = 'vis147a_session';
const mime = {'.html':'text/html; charset=utf-8','.css':'text/css; charset=utf-8','.js':'text/javascript; charset=utf-8','.mjs':'text/javascript; charset=utf-8','.json':'application/json; charset=utf-8','.wasm':'application/wasm','.svg':'image/svg+xml','.jpg':'image/jpeg','.jpeg':'image/jpeg','.png':'image/png','.webp':'image/webp','.gif':'image/gif','.pdf':'application/pdf','.mov':'video/quicktime','.mp4':'video/mp4','.ttf':'font/ttf','.woff2':'font/woff2','.txt':'text/plain; charset=utf-8','.md':'text/plain; charset=utf-8','.vlx':'application/json; charset=utf-8'};
const commonHeaders = {
  'Cache-Control':'private, no-store, max-age=0', 'Pragma':'no-cache',
  'X-Content-Type-Options':'nosniff', 'X-Robots-Tag':'noindex, nofollow, noarchive',
  // no-referrer makes browser form-navigation POSTs serialize Origin as null.
  // Keep same-origin form provenance while withholding cross-origin referrers.
  'Referrer-Policy':'same-origin', 'X-Frame-Options':'SAMEORIGIN',
  'Permissions-Policy':'camera=(), microphone=(), usb=(), serial=(), hid=(), bluetooth=(), geolocation=()',
  'Content-Security-Policy':"default-src 'self'; script-src 'self' 'unsafe-inline' 'unsafe-eval' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; font-src 'self' data:; connect-src 'self'; worker-src 'self' blob:; frame-src 'self'; frame-ancestors 'self'; object-src 'none'; base-uri 'self'; form-action 'self'"
};
export function passwordHash(password, salt = crypto.randomBytes(16).toString('hex')) {
  return `scrypt$${salt}$${crypto.scryptSync(password, salt, 32).toString('hex')}`;
}
function equal(a,b) { const aa=Buffer.from(a),bb=Buffer.from(b); return aa.length===bb.length && crypto.timingSafeEqual(aa,bb); }
function passwordMatches(password, encoded) {
  const [algorithm,salt,key]=encoded.split('$');
  if(algorithm!=='scrypt'||!/^[a-f0-9]{32}$/.test(salt)||!/^[a-f0-9]{64}$/.test(key))return false;
  return equal(crypto.scryptSync(password,salt,32).toString('hex'),key);
}
export function fingerprint(files,board='arduino:avr:uno') {
  return crypto.createHash('sha256').update(JSON.stringify([board,[...files].map(f=>({name:f.name,content:f.content})).sort((a,b)=>a.name.localeCompare(b.name))])).digest('hex');
}
function fail(res,status,message) { res.writeHead(status,{'Content-Type':'application/json; charset=utf-8'});res.end(JSON.stringify({error:message,detail:message})); }
function json(res,value,status=200){res.writeHead(status,{'Content-Type':'application/json; charset=utf-8'});res.end(JSON.stringify(value));}
function redirect(res,to){res.writeHead(303,{Location:to});res.end();}
async function body(req,max=2_000_000){let size=0,chunks=[];for await(const c of req){size+=c.length;if(size>max)throw new Error('body too large');chunks.push(c);}return Buffer.concat(chunks).toString('utf8');}
function loginPage(message='') {
  return `<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Private VIS147A dossier — Thamagicube</title><style>body{background:#0D1B2A;color:#EAEAEA;font:16px/1.6 monospace;max-width:600px;margin:12vh auto;padding:32px}h1{font-size:32px}label,input,button{display:block}input{background:#112238;color:white;border:1px solid #6DA7FF;padding:14px;width:90%;margin:12px 0}button{background:#0077FF;color:white;padding:12px 24px;border:0;font:inherit}small{color:#AAB8C6}</style><p>THAMAGICUBE / PRIVATE TECHNICAL DOSSIER</p><h1>VIS147A</h1><p>Authorized access is required for the dossier, simulator and files.</p><form method="post" action="/vis147a/login"><label for="password">Access password</label><input id="password" name="password" type="password" autocomplete="current-password" required maxlength="256"><button>Sign in</button></form><p>${message}</p><small>No private material is returned before server authorization.</small></html>`;
}
export function createHandler(options={}) {
  const cfg={passwordHash:process.env.VIS147A_PASSWORD_HASH||'',sessionSecret:process.env.VIS147A_SESSION_SECRET||'',dataRoot:process.env.VIS147A_DATA_ROOT||'',runtimeData:process.env.VIS147A_RUNTIME_DATA||'',privateZip:process.env.VIS147A_PRIVATE_ZIP||'',storage:process.env.VIS147A_STORAGE||'local',blobPrefix:process.env.VIS147A_BLOB_PREFIX||'vis147a/v1',backend:process.env.VELXIO_BACKEND_URL||'',backendToken:process.env.VELXIO_BACKEND_TOKEN||'',secureCookies:process.env.NODE_ENV==='production',root:PROJECT_ROOT,sessionTTL:4*3600,...options};
  const blob=cfg.storage==='blob'?(cfg.blobStorage||new PrivateBlobStorage({prefix:cfg.blobPrefix})):null;
  const configured=/^scrypt\$[a-f0-9]{32}\$[a-f0-9]{64}$/.test(cfg.passwordHash)&&cfg.sessionSecret.length>=32;
  const key=crypto.createHmac('sha256',cfg.sessionSecret||'unconfigured').update(cfg.passwordHash).digest();
  const attempts=new Map();
  function signedSession(){const token=Buffer.from(JSON.stringify({exp:Math.floor(Date.now()/1000)+cfg.sessionTTL,nonce:crypto.randomBytes(16).toString('hex')})).toString('base64url');return token+'.'+crypto.createHmac('sha256',key).update(token).digest('base64url');}
  function authenticated(req){
    const cookie=(req.headers.cookie||'').split(';').map(x=>x.trim()).find(x=>x.startsWith(COOKIE+'='));if(!cookie)return false;
    const [token,sig,...extra]=cookie.slice(COOKIE.length+1).split('.');if(!token||!sig||extra.length)return false;
    if(!equal(sig,crypto.createHmac('sha256',key).update(token).digest('base64url')))return false;
    try{const payload=JSON.parse(Buffer.from(token,'base64url'));return Number.isInteger(payload.exp)&&payload.exp>Math.floor(Date.now()/1000)&&payload.exp<=Math.floor(Date.now()/1000)+cfg.sessionTTL+10;}catch{return false;}
  }
  function sameOrigin(req){const origin=req.headers.origin;if(cfg.authDiagnostics)console.info('VIS147A auth headers',JSON.stringify({origin:origin??null,host:req.headers.host??null,forwardedHost:req.headers['x-forwarded-host']??null,forwardedProto:req.headers['x-forwarded-proto']??null}));if(!origin)return false;try{const u=new URL(origin);return u.host===req.headers.host&&(u.protocol==='https:'||(!cfg.secureCookies&&u.protocol==='http:'));}catch{return false;}}
  async function disk(res,req,root,relative,{attachment=false,fallback=''}={}){
    if(!root)return fail(res,503,'Private storage is not configured.');
    let target,base;
    try{if(relative.includes('\0')||relative.includes('\\'))return fail(res,404,'Not found.');base=await fs.realpath(root);target=await fs.realpath(path.resolve(base,relative));}catch(error){if(fallback&&error.code==='ENOENT')return disk(res,req,root,fallback);return fail(res,404,'Not found.');}
    if(target!==base&&!target.startsWith(base+path.sep))return fail(res,404,'Not found.');
    const info=await fs.stat(target);if(!info.isFile())return fallback?disk(res,req,root,fallback):fail(res,404,'Not found.');
    const ext=path.extname(target).toLowerCase();let start=0,end=info.size-1,status=200;
    if(req.headers.range){const m=/^bytes=(\d+)-(\d*)$/.exec(req.headers.range);if(!m)return fail(res,416,'Invalid range.');start=Number(m[1]);end=m[2]?Number(m[2]):end;if(start>end||end>=info.size){res.setHeader('Content-Range',`bytes */${info.size}`);return fail(res,416,'Invalid range.');}status=206;res.setHeader('Content-Range',`bytes ${start}-${end}/${info.size}`);}
    res.setHeader('Content-Type',mime[ext]||(path.basename(target)==='spinit'?'text/plain; charset=utf-8':'application/octet-stream'));res.setHeader('Content-Length',Math.max(0,end-start+1));res.setHeader('Accept-Ranges','bytes');
    if(attachment)res.setHeader('Content-Disposition',`attachment; filename*=UTF-8''${encodeURIComponent(path.basename(target))}`);
    res.writeHead(status);if(req.method==='HEAD')return res.end();createReadStream(target,{start,end}).on('error',()=>res.destroy()).pipe(res);
  }
  async function runtime(){try{return blob?await blob.json('catalog.json'):JSON.parse(await fs.readFile(path.join(cfg.runtimeData,'catalog.json'),'utf8'));}catch{return {assignments:[],runtime:{available:false,compileAvailable:false,precompiledAvailable:false,note:'Private catalog has not been prepared.'}};}}
  async function precompiled(input){
    if(input.for_hardware||input.board!=='arduino:avr:uno'||!Array.isArray(input.files))return {success:false,stdout:'',stderr:'',error:'Only browser Uno simulation is supported. Hardware uploads and C3/S3 emulation are disabled.'};
    if(input.project){const a=await runtime();const ref=a.assignments.flatMap(x=>x.projects).find(x=>x.url===input.project);if(!ref||ref.kind==='physical_reference')return {success:false,stdout:'',stderr:'',error:'This project is a wiring reference only. Do not Run.'};}
    const id=fingerprint(input.files,input.board);
    try{const index=blob?await blob.json('precompiled.json'):JSON.parse(await fs.readFile(path.join(cfg.runtimeData,'precompiled.json'),'utf8'));const row=index[id];if(!row)return null;const hex=blob?await blob.text('files',safeRelative(row.hexRelative),1_000_000):await fs.readFile(row.hexPath,'utf8');if(crypto.createHash('sha256').update(hex).digest('hex')!==row.hexSha256)return {success:false,stdout:'',stderr:'',error:'Precompiled firmware integrity check failed.'};return {success:true,hex_content:hex,stdout:'Exact-source precompiled Arduino Uno firmware. No new compilation or hardware upload performed.',stderr:'',has_wifi:false};}catch{return null;}
  }
  return async function handler(req,res){
    for(const [k,v] of Object.entries(commonHeaders))res.setHeader(k,v);
    try{
      const url=new URL(req.url,'http://local.invalid');let pathname;try{pathname=decodeURIComponent(url.pathname);}catch{return fail(res,400,'Malformed URL.');}
      if(cfg.authDiagnostics&&(pathname.includes('/simulator/')||pathname.startsWith('/wasm/')))res.once('finish',()=>console.info('VIS147A runtime request',JSON.stringify({path:pathname,status:res.statusCode,type:res.getHeader('Content-Type')})));
      if(pathname!==PREFIX&&!pathname.startsWith(PREFIX+'/'))return fail(res,404,'Not found.');
      if(!configured)return fail(res,503,'Private access is not configured. No dossier content is available.');
      if(pathname===PREFIX+'/login'){
        if(req.method==='GET'){res.setHeader('Content-Type','text/html; charset=utf-8');res.end(loginPage());return;}
        if(req.method!=='POST')return fail(res,405,'Method not allowed.');if(!sameOrigin(req))return fail(res,403,'Same-origin sign-in required.');
        const ip=req.socket?.remoteAddress||'serverless';const now=Date.now();for(const [k,v] of attempts)if(now-v.at>60000)attempts.delete(k);const rate=attempts.get(ip)||{at:now,count:0};if(rate.count>=5)return fail(res,429,'Too many attempts; wait one minute.');rate.count++;attempts.set(ip,rate);if(attempts.size>1000)attempts.clear();
        const text=await body(req,2048);const pass=new URLSearchParams(text).get('password')||'';if(pass.length>256||!passwordMatches(pass,cfg.passwordHash))return fail(res,401,'Sign-in failed.');
        res.setHeader('Set-Cookie',`${COOKIE}=${signedSession()}; Path=/vis147a; HttpOnly; SameSite=Strict; Max-Age=${cfg.sessionTTL}${cfg.secureCookies?'; Secure':''}`);return redirect(res,PREFIX);
      }
      if(!authenticated(req)){if(pathname===PREFIX){return redirect(res,PREFIX+'/login');}return fail(res,401,'Authorization required.');}
      if(req.method==='POST'&&!sameOrigin(req))return fail(res,403,'Same-origin request required.');
      if(pathname===PREFIX+'/logout'&&req.method==='POST'){res.setHeader('Set-Cookie',`${COOKIE}=; Path=/vis147a; HttpOnly; SameSite=Strict; Max-Age=0${cfg.secureCookies?'; Secure':''}`);return redirect(res,PREFIX+'/login');}
      if(pathname===PREFIX+'/api/catalog'&&req.method==='GET'){const a=await runtime();a.runtime={...a.runtime,available:true,compileAvailable:!!cfg.backend,precompiledAvailable:true,note:cfg.backend?'Exact-source Uno firmware and optional edited-sketch compiler are available. C3/S3 are references only.':'Exact-source precompiled Uno simulations are available. Edited sketches need a separately configured compilation backend. C3/S3 are references only.'};return json(res,a);}
      if(pathname===PREFIX+'/api/precompiled'&&req.method==='POST'){let input;try{input=JSON.parse(await body(req));}catch{return fail(res,400,'Invalid request.');}return json(res,{result:await precompiled(input)});}
      if(pathname.startsWith(PREFIX+'/api/velxio/')){
        const route=pathname.slice((PREFIX+'/api/velxio').length);
        if(route==='/news/feed')return json(res,{enabled:false,items:[]});
        if(route==='/health')return json(res,{status:'ok',precompiled:true,dynamic_compiler:!!cfg.backend});
        if(!(/^\/compile\/(start|status\/[a-zA-Z0-9_-]+)$/.test(route)))return fail(res,403,'This integration exposes compilation only. Hardware, sharing and cloud APIs are disabled.');
        if(!cfg.backend)return fail(res,501,'Edited-source compilation is not configured. Restore the exact project source to Run its precompiled Uno firmware.');
        const input=req.method==='POST'?await body(req):undefined;
        if(input){const b=JSON.parse(input);if(b.for_hardware||b.board_fqbn!=='arduino:avr:uno')return fail(res,403,'Only Uno browser simulation compilation is allowed.');}
        const headers={'Content-Type':'application/json'};if(cfg.backendToken)headers.Authorization='Bearer '+cfg.backendToken;
        const response=await fetch(cfg.backend.replace(/\/$/,'')+'/api'+route,{method:req.method,headers,body:input,signal:AbortSignal.timeout(25000),redirect:'error'});res.writeHead(response.status,{'Content-Type':'application/json; charset=utf-8'});return res.end(Buffer.from(await response.arrayBuffer()));
      }
      if(!['GET','HEAD'].includes(req.method))return fail(res,405,'Method not allowed.');
      if(pathname===PREFIX||pathname===PREFIX+'/')return disk(res,req,path.join(cfg.root,'app'),'portal.html');
      if(pathname.startsWith(PREFIX+'/ui/'))return disk(res,req,path.join(cfg.root,'app'),pathname.slice((PREFIX+'/ui/').length));
      if(pathname.startsWith(PREFIX+'/files/')){
        const relative=pathname.slice((PREFIX+'/files/').length);const ext=path.extname(relative).toLowerCase();
        if(relative==='Downloads/VIS147A-complete-private.zip'&&cfg.privateZip)return disk(res,req,path.dirname(cfg.privateZip),path.basename(cfg.privateZip),{attachment:true});
        const fileOptions={attachment:!['.pdf','.jpg','.jpeg','.png','.gif','.webp','.mov','.mp4'].includes(ext)};
        return blob?blob.serve(req,res,relative,fileOptions):disk(res,req,cfg.dataRoot,relative,fileOptions);
      }
      if(pathname===PREFIX+'/simulator'||pathname.startsWith(PREFIX+'/simulator/')){
        const relative=pathname.slice((PREFIX+'/simulator').length).replace(/^\//,'');
        // Only the actual editor routes use SPA fallback. In particular,
        // ngspice's extensionless spinit is an asset, never index.html.
        return disk(res,req,path.join(cfg.root,'vendor/velxio-dist'),relative||'index.html',{fallback:/^editor\/?$/.test(relative)?'index.html':''});
      }
      return fail(res,404,'Not found.');
    }catch(error){if(!res.headersSent)fail(res,500,'Request could not be completed.');else res.destroy();}
  };
}
export function createServer(options={}){return http.createServer(createHandler(options));}
