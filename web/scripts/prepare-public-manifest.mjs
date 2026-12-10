import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import {fileURLToPath} from 'node:url';

const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
// Every public file is named here. New files require an intentional addition;
// a private file accidentally copied beside source cannot enter the manifest.
const names=[
 '.env.example','.gitignore','LOCAL-VERIFICATION.json','README.md','VELXIO-LICENSE.txt',
 'package.json','package-lock.json','vercel.json','wrangler.jsonc','api/entry.mjs',
 'app/portal.html','app/portal.css','app/fonts/OFL.txt','app/fonts/SpaceMono-Bold.ttf','app/fonts/SpaceMono-Regular.ttf',
 'patches/upstream-local-rgb.patch','scripts/build-velxio.mjs','scripts/hash-password.mjs',
 'scripts/prepare-data.mjs','scripts/prepare-reading-content.mjs','scripts/prepare-public-manifest.mjs','scripts/preview-local.mjs','scripts/velxio-runtime-transform.mjs',
 'server/app.mjs','server/blob-storage.mjs','server/local.mjs',
 'test/access.test.mjs','test/blob-storage.test.mjs','test/worker.test.mjs','worker/index.mjs','worker/prepare-assets.mjs',
];
const files=[];
for(const relative of names.sort()){
 const info=await fs.lstat(path.join(root,relative));if(!info.isFile()||info.isSymbolicLink())throw new Error('Public integration source must be a regular file: '+relative);
 const bytes=await fs.readFile(path.join(root,relative));
 files.push({path:relative,bytes:bytes.length,sha256:crypto.createHash('sha256').update(bytes).digest('hex')});
}
const manifest={preparedAt:new Date().toISOString(),purpose:'Explicit public integration source allowlist only; no private dossier assets, catalog or credentials.',files,
 excluded:['vendor/','.cache/','node_modules/','.vercel/','.wrangler/','.private-worker-assets/','.env* except .env.example','.dev.vars*','private-data/','sibling vis147a-private-runtime/'],
 upstream:{url:'https://github.com/davidmonterocrespo24/velxio',commit:'e19a166cd6d3a80f74857dc319a454f0b35e5804',license:'AGPL-3.0',patch:'patches/upstream-local-rgb.patch',rebuild:'scripts/build-velxio.mjs',runtimeTransform:'scripts/velxio-runtime-transform.mjs'}};
await fs.writeFile(path.join(root,'PUBLIC-SOURCE-MANIFEST.json'),JSON.stringify(manifest,null,2)+'\n');
console.log(JSON.stringify({publicSourceFiles:files.length,bytes:files.reduce((n,f)=>n+f.bytes,0),privateAssetsIncluded:false}));
