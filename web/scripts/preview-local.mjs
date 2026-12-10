import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import {createServer,passwordHash} from '../server/app.mjs';

const filename=process.env.VIS147A_PREVIEW_CONFIG;
if(!filename||!process.env.VIS147A_DATA_ROOT||!process.env.VIS147A_RUNTIME_DATA)throw new Error('Set an external VIS147A_PREVIEW_CONFIG filename and the two private data paths.');
await fs.mkdir(path.dirname(filename),{recursive:true,mode:0o700});
let config;
try{config=JSON.parse(await fs.readFile(filename,'utf8'));}catch{const password=crypto.randomBytes(24).toString('base64url');config={password,passwordHash:passwordHash(password),sessionSecret:crypto.randomBytes(48).toString('hex')};await fs.writeFile(filename,JSON.stringify(config,null,2),{mode:0o600});}
const server=createServer({passwordHash:config.passwordHash,sessionSecret:config.sessionSecret,dataRoot:process.env.VIS147A_DATA_ROOT,runtimeData:process.env.VIS147A_RUNTIME_DATA,secureCookies:false,authDiagnostics:process.env.VIS147A_AUTH_DIAGNOSTICS==='1'});
server.listen(Number(process.env.PORT||8787),'127.0.0.1',()=>console.log('Protected local preview is ready. Credentials are stored only in the configured external private file.'));
