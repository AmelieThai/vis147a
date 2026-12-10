import fs from 'node:fs/promises';
import path from 'node:path';
import {fileURLToPath,pathToFileURL} from 'node:url';
import {execFileSync} from 'node:child_process';
import {patchNgspiceClient,patchNgspiceWorker,patchProtectedAssetPaths} from './velxio-runtime-transform.mjs';

const root=path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const source=process.env.VELXIO_SOURCE_ROOT;
if(!source)throw new Error('Set VELXIO_SOURCE_ROOT to a checkout of the pinned upstream Velxio source with frontend dependencies installed. See README.md.');
const commit=execFileSync('git',['-C',source,'rev-parse','HEAD'],{encoding:'utf8'}).trim();
if(commit!=='e19a166cd6d3a80f74857dc319a454f0b35e5804')throw new Error('Use the pinned upstream Velxio commit documented in README.md.');
const sourceAssetInventory={commit,files:execFileSync('git',['-C',source,'ls-tree','-r','--name-only','-z',commit,'--','frontend/public/'],{encoding:'utf8'}).split('\0').filter(Boolean).map(name=>name.replace(/^frontend\/public\//,''))};
if(process.argv.includes('--index-assets-only')){
 const filename=path.join(root,'vendor/velxio-build.json');const current=JSON.parse(await fs.readFile(filename,'utf8'));
 if(current.commit!==commit)throw new Error('Existing runtime does not match the pinned source commit.');
 await fs.writeFile(filename,JSON.stringify({...current,sourceAssetInventory},null,2)+'\n');
 console.log('Pinned upstream asset inventory refreshed; runtime files are unchanged.');process.exit(0);
}
const frontend=path.join(source,'frontend');
// Upstream manualChunks uses paths relative to the frontend working directory.
process.chdir(frontend);
const {build}=await import(pathToFileURL(path.join(frontend,'node_modules/vite/dist/node/index.js')));
const base='/vis147a/simulator/';
const boot=`
window.__VELXIO_API_BASE__='/vis147a/api/velxio';
globalThis.__velxio_project_only_file__=(name)=>/\\.(txt|md)$/i.test(name);
const portfolioProject=new URLSearchParams(location.search).get('project');
const nativeFetch=window.fetch.bind(window);
window.fetch=(input,init)=>{
 const raw=typeof input==='string'?input:input instanceof URL?input.href:input.url;
 const u=new URL(raw,location.href);
 if(u.origin===location.origin){
  if(/^\\/api(?:\\/|$)/.test(u.pathname))u.pathname='/vis147a/api/velxio'+u.pathname.slice(4);
  else if(/^\\/(?:wasm|bus-chips|components|monaco|examples-thumbs|boards)(?:\\/|$)/.test(u.pathname)||u.pathname==='/components-metadata.json')u.pathname='${base}'+u.pathname.slice(1);
 }
 return nativeFetch(input instanceof Request?new Request(u.href,input):u.href,init);
};
window.__velxio_prebuilt_firmware__=async(files,board)=>{
 const response=await nativeFetch('/vis147a/api/precompiled',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({files,board,project:portfolioProject}),credentials:'same-origin'});
 if(!response.ok)return {success:false,stdout:'',stderr:'',error:'Authorized precompiled firmware is unavailable.'};
 return (await response.json()).result;
};
async function mountPrivateDossier(){
 if(portfolioProject){
  const u=new URL(portfolioProject,location.origin);
  if(u.origin!==location.origin||!u.pathname.startsWith('/vis147a/files/')||!u.pathname.endsWith('.vlx'))throw new Error('Only protected same-origin VLX projects may be imported.');
  const response=await nativeFetch(u.href,{credentials:'same-origin'});if(!response.ok)throw new Error('Project authorization or loading failed.');
  const {importVlxFile}=await import('./utils/vlxFile');
  await importVlxFile(new File([await response.text()],u.pathname.split('/').pop(),{type:'application/json'}));
 }
 createRoot(document.getElementById('root')!).render(<App />);
}
void mountPrivateDossier().catch(error=>{document.getElementById('root')!.textContent='Private simulator could not load: '+error.message;});
`;
const integration={name:'vis147a-private-integration',enforce:'pre',transform(code,id){
 if(id.endsWith('/src/simulation/spice/wasm/NgSpiceInteractive.ts'))code=patchNgspiceClient(code);
 if(id.endsWith('/src/simulation/spice/wasm/ngspice-interactive-worker.js'))code=patchNgspiceWorker(code);
 if(id.endsWith('/src/App.tsx'))code=code.replace('<Router>','<Router basename="/vis147a/simulator">');
 if(id.endsWith('/src/main.tsx'))code=code.replace("createRoot(document.getElementById('root')!).render(<App />);",boot);
 if(id.includes('/src/')&&!id.includes('/__tests__/')){
  code=patchProtectedAssetPaths(code,base);
 }
 return {code,map:null};
}};
await fs.mkdir(path.join(root,'vendor'),{recursive:true});
await build({configFile:path.join(frontend,'vite.config.ts'),root:frontend,base,plugins:[integration],build:{outDir:path.join(root,'vendor/velxio-dist'),emptyOutDir:true,sourcemap:false},define:{'import.meta.env.VITE_API_BASE':JSON.stringify('/vis147a/api/velxio')}});
// Never package local/private project assets copied into the upstream dev server.
for(const name of ['storm-within','hw-rendus'])await fs.rm(path.join(root,'vendor/velxio-dist',name),{recursive:true,force:true});
await fs.copyFile(path.join(source,'LICENSE'),path.join(root,'vendor/velxio-dist/VELXIO-LICENSE.txt'));
const changes=execFileSync('git',['-C',source,'diff','--','frontend/src/simulation/parts/SensorParts.ts'],{encoding:'utf8'});
await fs.mkdir(path.join(root,'patches'),{recursive:true});
await fs.writeFile(path.join(root,'patches/upstream-local-rgb.patch'),changes);
await fs.writeFile(path.join(root,'vendor/velxio-build.json'),JSON.stringify({upstream:'https://github.com/davidmonterocrespo24/velxio',commit,sourceAssetInventory,license:'AGPL-3.0',integrationSource:'scripts/build-velxio.mjs',sourceRootNotPublished:true,privateDevelopmentAssetsExcluded:['storm-within','hw-rendus']},null,2));
console.log('Protected same-origin Velxio build complete. No backend or hardware upload endpoint was deployed.');
