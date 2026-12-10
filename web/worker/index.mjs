const P='/vis147a', COOKIE='vis147a_session', TTL=14400;
const encoder=new TextEncoder();
const manifests=new WeakMap();
const failures=new Map();
const policy={
 'Cache-Control':'private, no-store, max-age=0','CDN-Cache-Control':'no-store','Cloudflare-CDN-Cache-Control':'no-store',
 'X-Content-Type-Options':'nosniff','X-Robots-Tag':'noindex, nofollow, noarchive','Referrer-Policy':'same-origin','X-Frame-Options':'SAMEORIGIN',
 'Permissions-Policy':'camera=(), microphone=(), usb=(), serial=(), hid=(), bluetooth=(), geolocation=()',
 'Content-Security-Policy':"default-src 'self'; script-src 'self' 'unsafe-inline' 'unsafe-eval' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; font-src 'self' data:; connect-src 'self'; worker-src 'self' blob:; frame-src 'self'; frame-ancestors 'self'; object-src 'none'; base-uri 'self'; form-action 'self'"
};
const hex=bytes=>[...new Uint8Array(bytes)].map(x=>x.toString(16).padStart(2,'0')).join('');
export async function sha(text){return hex(await crypto.subtle.digest('SHA-256',typeof text==='string'?encoder.encode(text):text));}
const b64=bytes=>btoa(String.fromCharCode(...new Uint8Array(bytes))).replaceAll('+','-').replaceAll('/','_').replace(/=+$/,'');
const unb64=s=>Uint8Array.from(atob(s.replaceAll('-','+').replaceAll('_','/')),x=>x.charCodeAt(0));
async function signingKey(env){return crypto.subtle.importKey('raw',await crypto.subtle.digest('SHA-256',encoder.encode(env.VIS147A_SESSION_SECRET+'\0'+env.VIS147A_ACCESS_PASSWORD)),{name:'HMAC',hash:'SHA-256'},false,['sign','verify']);}
async function session(env){const data=b64(encoder.encode(JSON.stringify({exp:Math.floor(Date.now()/1000)+TTL,nonce:crypto.randomUUID()})));return data+'.'+b64(await crypto.subtle.sign('HMAC',await signingKey(env),encoder.encode(data)));}
async function authorized(request,env){const value=(request.headers.get('cookie')||'').split(';').map(s=>s.trim()).find(s=>s.startsWith(COOKIE+'='));if(!value)return false;try{const[data,sig,...rest]=value.slice(COOKIE.length+1).split('.');if(rest.length||!await crypto.subtle.verify('HMAC',await signingKey(env),unb64(sig),encoder.encode(data)))return false;const t=JSON.parse(new TextDecoder().decode(unb64(data)));return Number.isInteger(t.exp)&&t.exp>Math.floor(Date.now()/1000)&&t.exp<=Math.floor(Date.now()/1000)+TTL+10;}catch{return false;}}
function response(body,status=200,headers={}){return new Response(body,{status,headers:{...policy,...headers}});}
const json=(object,status=200)=>response(JSON.stringify(object),status,{'Content-Type':'application/json; charset=utf-8'});
const error=(status,message)=>json({error:message,detail:message},status);
const redirect=to=>response(null,303,{Location:to});
function originOK(request){return request.headers.get('origin')===new URL(request.url).origin;}
function safePath(p){return typeof p==='string'&&!p.includes('\0')&&!p.includes('\\')&&!p.split('/').some(x=>x==='.'||x==='..');}
export function parseRange(header,size){
 if(!header)return{status:200,start:0,end:size-1,length:size};
 const m=/^bytes=(\d*)-(\d*)$/.exec(header);if(!m||(!m[1]&&!m[2])||size===0)throw new RangeError();
 let start,end;if(!m[1]){const n=Number(m[2]);if(!Number.isSafeInteger(n)||n<=0)throw new RangeError();start=Math.max(0,size-n);end=size-1;}else{start=Number(m[1]);end=m[2]?Number(m[2]):size-1;if(!Number.isSafeInteger(start)||!Number.isSafeInteger(end)||start>=size||end<start)throw new RangeError();end=Math.min(end,size-1);}
 return{status:206,start,end,length:end-start+1,contentRange:`bytes ${start}-${end}/${size}`};
}
async function manifest(env){
 if(!manifests.has(env.ASSETS))manifests.set(env.ASSETS,(async()=>{const r=await env.ASSETS.fetch(new Request('https://private-assets.invalid/__private/manifest.json'));if(!r.ok)throw new Error('Private asset manifest unavailable.');const m=await r.json();if(m.version!==1||!m.files)throw new Error('Invalid manifest.');return m;})());
 return manifests.get(env.ASSETS);
}
function chunkStream(file,range,env){
 let index=0,offset=0,cancelled=false,reader=null,received=0,chunk;
 while(index<file.chunks.length&&offset+file.chunks[index].size<=range.start){offset+=file.chunks[index++].size;}
 return new ReadableStream({async pull(controller){
  try{while(!cancelled){
   if(!reader){
    if(index>=file.chunks.length||offset>range.end){controller.close();return;}
    chunk=file.chunks[index++];received=0;
    const r=await env.ASSETS.fetch(new Request('https://private-assets.invalid'+chunk.path));
    if(!r.ok||!r.body)throw new Error('Private chunk unavailable.');
    if(cancelled){await r.body.cancel();return;}reader=r.body.getReader();
   }
   const part=await reader.read();if(cancelled)return;
   if(part.done){reader.releaseLock();reader=null;if(received!==chunk.size)throw new Error('Private chunk length mismatch.');offset+=chunk.size;continue;}
   const position=offset+received;received+=part.value.byteLength;
   if(received>chunk.size)throw new Error('Private chunk length mismatch.');
   const from=Math.max(0,range.start-position),to=Math.min(part.value.byteLength,range.end-position+1);
   if(to>from){controller.enqueue(part.value.subarray(from,to));if(position+to>range.end){await reader.cancel();reader=null;controller.close();}return;}
  }}catch(e){if(reader)await reader.cancel().catch(()=>{});reader=null;if(!cancelled)controller.error(e);}
 },async cancel(reason){cancelled=true;if(reader)await reader.cancel(reason);}});
}
async function requestText(request,max){
 if(Number(request.headers.get('content-length')||0)>max)throw new RangeError('Request too large.');
 if(!request.body)return'';const reader=request.body.getReader(),decoder=new TextDecoder();let size=0,text='';
 try{while(true){const part=await reader.read();if(part.done)return text+decoder.decode();size+=part.value.byteLength;if(size>max){await reader.cancel();throw new RangeError('Request too large.');}text+=decoder.decode(part.value,{stream:true});}}finally{reader.releaseLock();}
}
async function privateText(key,env,max=8_000_000){const m=await manifest(env),file=m.files[key];if(!file||file.size>max)throw new Error('Private metadata unavailable.');return new Response(chunkStream(file,parseRange(null,file.size),env)).text();}
async function catalog(env){return JSON.parse(await privateText('/__runtime/catalog.json',env));}
export function nativeRangeStream(file,range,env,createFixed=length=>new FixedLengthStream(length)){
 // Pipe complete asset bodies natively. Only the first/last partial chunks need
 // JS clipping, keeping the per-read callback cost bounded for large downloads.
 const fixed=createFixed(range.length);
 (async()=>{
  let offset=0,written=0;
  for(const chunk of file.chunks){
   const from=Math.max(0,range.start-offset),to=Math.min(chunk.size,range.end-offset+1);offset+=chunk.size;
   if(to<=from)continue;
   if(from===0&&to===chunk.size){
    const r=await env.ASSETS.fetch(new Request('https://private-assets.invalid'+chunk.path));
    if(!r.ok||!r.body)throw new Error('Private chunk unavailable.');
    const length=r.headers.get('content-length');if(length!==null&&Number(length)!==chunk.size){await r.body.cancel();throw new Error('Private chunk length mismatch.');}
    await r.body.pipeTo(fixed.writable,{preventClose:true});
   }else{
    await chunkStream({size:chunk.size,chunks:[chunk]},{start:from,end:to-1,length:to-from},env).pipeTo(fixed.writable,{preventClose:true});
   }
   written+=to-from;if(offset>range.end)break;
  }
  if(written!==range.length)throw new Error('Private file length mismatch.');
  const writer=fixed.writable.getWriter();try{await writer.close();}finally{writer.releaseLock();}
 })().catch(async error=>{try{await fixed.writable.abort(error);}catch{}});
 return fixed.readable;
}
async function fileResponse(key,request,env){
 const m=await manifest(env),file=m.files[key];if(!file)return error(404,'Not found.');let range;
 try{range=parseRange(request.headers.get('range'),file.size);}catch{return response(null,416,{'Content-Range':`bytes */${file.size}`});}
 const headers={'Content-Type':file.contentType||'application/octet-stream','Content-Length':String(range.length),'Accept-Ranges':'bytes'};
 if(range.contentRange)headers['Content-Range']=range.contentRange;
 if(key.startsWith(P+'/files/')&&!/\.(pdf|jpg|jpeg|png|gif|webp|mov|mp4)$/i.test(key))headers['Content-Disposition']=`attachment; filename*=UTF-8''${encodeURIComponent(key.split('/').pop())}`;
 const body=request.method==='HEAD'?null:typeof FixedLengthStream==='undefined'?chunkStream(file,range,env):nativeRangeStream(file,range,env);
 return response(body,range.status,headers);
}
function loginHTML(){return`<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Private VIS147A technical dossier</title><style>body{background:#0D1B2A;color:#EAEAEA;font:16px/1.6 monospace;max-width:600px;margin:12vh auto;padding:32px}input,button{display:block;padding:14px;font:inherit;margin:12px 0}input{background:#112238;color:white;border:1px solid #6DA7FF;width:90%}button{background:#0077FF;color:white;border:0}</style><p>THAMAGICUBE / PRIVATE TECHNICAL DOSSIER</p><h1>VIS147A</h1><p>Server authorization protects the dossier, simulator and every file.</p><form method="post" action="/vis147a/login"><label for="password">Access password</label><input id="password" name="password" type="password" autocomplete="current-password" required maxlength="256"><button>Sign in</button></form></html>`;}
export default {async fetch(request,env){
 try{
  const u=new URL(request.url);let pathname;try{pathname=decodeURIComponent(u.pathname);}catch{return error(400,'Malformed URL.');}
  // Authentication is before every ASSETS.fetch, on all paths, not just /vis147a.
  if(typeof env.VIS147A_ACCESS_PASSWORD!=='string'||env.VIS147A_ACCESS_PASSWORD.length<24||typeof env.VIS147A_SESSION_SECRET!=='string'||env.VIS147A_SESSION_SECRET.length<32||!env.ASSETS)return error(503,'Private access is not configured.');
  if(pathname===P+'/login'){
   if(request.method==='GET')return response(loginHTML(),200,{'Content-Type':'text/html; charset=utf-8'});
   if(request.method!=='POST')return error(405,'Method not allowed.');if(!originOK(request))return error(403,'Same-origin sign-in required.');
   let text;try{text=await requestText(request,2048);}catch{return error(413,'Request too large.');}
   const ip=request.headers.get('cf-connecting-ip')||'local';const now=Date.now();for(const[k,v]of failures)if(now-v.at>60000)failures.delete(k);const limit=failures.get(ip)||{at:now,count:0};if(limit.count>=5)return error(429,'Too many attempts; wait one minute.');limit.count++;failures.set(ip,limit);
   const candidate=new URLSearchParams(text).get('password')||'';const a=await sha(candidate),b=await sha(env.VIS147A_ACCESS_PASSWORD);let difference=0;for(let i=0;i<a.length;i++)difference|=a.charCodeAt(i)^b.charCodeAt(i);if(difference)return error(401,'Sign-in failed.');
   const secure=u.protocol==='https:'?'; Secure':'';return response(null,303,{Location:P,'Set-Cookie':`${COOKIE}=${await session(env)}; Path=/vis147a; HttpOnly; SameSite=Strict; Max-Age=${TTL}${secure}`});
  }
  if(!await authorized(request,env)){if(pathname===P||pathname==='/')return redirect(P+'/login');return error(401,'Authorization required.');}
  if(!safePath(pathname))return error(404,'Not found.');
  if(request.method==='POST'&&!originOK(request))return error(403,'Same-origin request required.');
  if(pathname===P+'/logout'&&request.method==='POST')return response(null,303,{Location:P+'/login','Set-Cookie':`${COOKIE}=; Path=/vis147a; HttpOnly; SameSite=Strict; Max-Age=0${u.protocol==='https:'?'; Secure':''}`});
  if(pathname===P+'/api/catalog'&&request.method==='GET'){const c=await catalog(env);c.runtime={available:true,compileAvailable:false,precompiledAvailable:true,note:'Exact-source precompiled Uno simulation is available. Edited-source compilation and C3/S3 emulation are not hosted here.'};return json(c);}
  if(pathname===P+'/api/precompiled'&&request.method==='POST'){
   let text;try{text=await requestText(request,2_000_000);}catch{return error(413,'Request too large.');}let input;try{input=JSON.parse(text);}catch{return error(400,'Invalid request.');}
   if(input.board!=='arduino:avr:uno'||input.for_hardware||!Array.isArray(input.files))return json({result:{success:false,stdout:'',stderr:'',error:'Only Uno browser simulation is supported. C3/S3 and hardware uploads are disabled.'}});
   const c=await catalog(env),project=c.assignments.flatMap(a=>a.projects).find(p=>p.url===input.project);if(!project||project.kind==='physical_reference')return json({result:{success:false,stdout:'',stderr:'',error:'Physical wiring reference only — do not Run.'}});
   const files=input.files.map(f=>({name:f.name,content:f.content})).sort((a,b)=>a.name.localeCompare(b.name));const key=await sha(JSON.stringify([input.board,files]));const index=JSON.parse(await privateText('/__runtime/precompiled.json',env));const row=index[key];if(!row)return json({result:null});
   if(!safePath(row.hexRelative)||row.hexRelative.startsWith('/'))return error(503,'Firmware metadata unavailable.');const hex=await privateText(P+'/files/'+row.hexRelative,env,1_000_000);if(await sha(hex)!==row.hexSha256)return error(503,'Firmware integrity check failed.');
   return json({result:{success:true,hex_content:hex,stdout:'Existing exact-source Uno firmware; no new compilation or hardware upload.',stderr:'',has_wifi:false}});
  }
  if(pathname.startsWith(P+'/api/velxio/')){if(pathname.endsWith('/news/feed'))return json({enabled:false,items:[]});if(pathname.endsWith('/health'))return json({status:'ok',precompiled:true,dynamic_compiler:false});return error(pathname.includes('/compile/')?501:403,'Edited compilation, physical upload and cloud-sharing APIs are not hosted here. Restore a selected exact-source Uno project to Run.');}
  if(!['GET','HEAD'].includes(request.method))return error(405,'Method not allowed.');
  if(pathname==='/'||pathname===P||pathname===P+'/')return fileResponse(P+'/ui/portal.html',request,env);
  if(pathname===P+'/simulator'||pathname.startsWith(P+'/simulator/')){
   const m=await manifest(env);let target=pathname;
   // Resolve real files first; only these known editor URLs are SPA routes.
   if(!Object.hasOwn(m.files,target)&&[P+'/simulator',P+'/simulator/',P+'/simulator/editor',P+'/simulator/editor/'].includes(pathname))target=P+'/simulator/index.html';
   return fileResponse(target,request,env);
  }
  if(pathname.startsWith(P+'/files/')||pathname.startsWith(P+'/ui/'))return fileResponse(pathname,request,env);
  // Internal manifest/chunk URLs never become direct public asset routes.
  return error(404,'Not found.');
 }catch{return error(503,'Private application data is unavailable.');}
}};
