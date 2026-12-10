import crypto from 'node:crypto';
import {Readable} from 'node:stream';
import {pipeline} from 'node:stream/promises';
import path from 'node:path';

export class StorageError extends Error {constructor(status,message,size){super(message);this.status=status;this.size=size;}}
export function safeRelative(value){
 if(typeof value!=='string'||!value||value.startsWith('/')||value.includes('\\')||value.includes('\0')||value.split('/').some(s=>!s||s==='.'||s==='..'))throw new StorageError(404,'Not found.');
 return value;
}
export function blobKey(prefix,kind,relative){
 safeRelative(prefix);safeRelative(relative);if(!['files','runtime'].includes(kind))throw new StorageError(404,'Not found.');
 return prefix+'/'+kind+'/'+(kind==='files'?crypto.createHash('sha256').update(relative).digest('hex'):relative);
}
export function byteRange(header,size){
 if(!header)return null;
 const m=/^bytes=(\d*)-(\d*)$/.exec(header);if(!m||(!m[1]&&!m[2])||size===0)throw new StorageError(416,'Invalid range.',size);
 let start,end;
 if(!m[1]){const suffix=Number(m[2]);if(!Number.isSafeInteger(suffix)||suffix<=0)throw new StorageError(416,'Invalid range.',size);start=Math.max(0,size-suffix);end=size-1;}
 else{start=Number(m[1]);end=m[2]?Number(m[2]):size-1;if(!Number.isSafeInteger(start)||!Number.isSafeInteger(end)||start>=size||end<start)throw new StorageError(416,'Invalid range.',size);end=Math.min(end,size-1);}
 return{start,end,header:`bytes=${start}-${end}`,contentRange:`bytes ${start}-${end}/${size}`,length:end-start+1};
}
export class PrivateBlobStorage {
 constructor({prefix='vis147a/v1',token,client}={}){safeRelative(prefix);this.prefix=prefix;this.token=token;this.client=client;}
 async sdk(){return this.client||(this.client=await import('@vercel/blob'));}
 auth(){return this.token?{token:this.token}:{};}
 async open(kind,relative,{range,head=false,signal}={}){
  const key=blobKey(this.prefix,kind,relative),sdk=await this.sdk();let metadata,part;
  try{
   if(head||range){metadata=await sdk.head(key,this.auth());if(!Number.isSafeInteger(metadata.size)||metadata.size<0)throw new StorageError(502,'Invalid private storage metadata.');part=byteRange(range,metadata.size);}
   if(head)return{status:part?206:200,size:metadata.size,length:part?.length??metadata.size,contentRange:part?.contentRange,contentType:metadata.contentType||'application/octet-stream',stream:null};
   const result=await sdk.get(key,{access:'private',useCache:false,...this.auth(),abortSignal:signal,...(part?{headers:{Range:part.header}}:{})});
   if(!result)throw new StorageError(404,'Not found.');
   if(result.statusCode!==200||!result.stream)throw new StorageError(502,'Unexpected private storage response.');
   if(part&&result.headers.get('content-range')!==part.contentRange){await result.stream.cancel();throw new StorageError(502,'Private storage did not honor the byte range.');}
   return{status:part?206:200,size:metadata?.size??result.blob.size,length:part?.length??result.blob.size,contentRange:part?.contentRange,contentType:result.blob.contentType||'application/octet-stream',stream:result.stream};
  }catch(error){if(error instanceof StorageError)throw error;if(error?.name==='BlobNotFoundError')throw new StorageError(404,'Not found.');throw new StorageError(503,'Private storage is unavailable.');}
 }
 async text(kind,relative,max=8_000_000){const r=await this.open(kind,relative);const reader=r.stream.getReader();let bytes=0,chunks=[];try{while(true){const{value,done}=await reader.read();if(done)break;bytes+=value.byteLength;if(bytes>max){await reader.cancel();throw new StorageError(502,'Private metadata exceeds its size limit.');}chunks.push(Buffer.from(value));}}finally{reader.releaseLock();}return Buffer.concat(chunks).toString('utf8');}
 async json(relative){return JSON.parse(await this.text('runtime',relative));}
 async serve(req,res,relative,{attachment=false}={}){
  const controller=new AbortController();const cancel=()=>controller.abort();res.once('close',cancel);
  try{const r=await this.open('files',relative,{range:req.headers.range,head:req.method==='HEAD',signal:controller.signal});
   res.setHeader('Content-Type',r.contentType);if(Number.isSafeInteger(r.length))res.setHeader('Content-Length',r.length);res.setHeader('Accept-Ranges','bytes');if(r.contentRange)res.setHeader('Content-Range',r.contentRange);
   if(attachment)res.setHeader('Content-Disposition',`attachment; filename*=UTF-8''${encodeURIComponent(path.basename(relative))}`);
   res.writeHead(r.status);if(req.method==='HEAD')return res.end();await pipeline(Readable.fromWeb(r.stream),res);
  }catch(error){if(res.headersSent)return res.destroy();if(error.size!==undefined)res.setHeader('Content-Range',`bytes */${error.size}`);res.writeHead(error.status||503,{'Content-Type':'application/json; charset=utf-8'});res.end(JSON.stringify({error:error instanceof StorageError?error.message:'Private storage is unavailable.'}));}
  finally{res.off('close',cancel);}
 }
}
