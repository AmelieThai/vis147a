import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import {fingerprint} from '../server/app.mjs';
import {readingContent} from './prepare-reading-content.mjs';

const dataRoot=process.env.VIS147A_DATA_ROOT;
const output=process.env.VIS147A_RUNTIME_DATA;
if(!dataRoot||!output)throw new Error('Set VIS147A_DATA_ROOT and VIS147A_RUNTIME_DATA to private paths outside the public source repository.');
const absoluteData=await fs.realpath(dataRoot);
const project=await fs.realpath(new URL('..',import.meta.url));
if(path.resolve(output).startsWith(project+path.sep))throw new Error('Keep the private runtime catalog outside the public source repository.');
const url=p=>'/vis147a/files/'+p.split(path.sep).map(encodeURIComponent).join('/');
const hash=text=>crypto.createHash('sha256').update(text).digest('hex');
const hw=JSON.parse(await fs.readFile(path.join(absoluteData,'_audit/velxio_hw1-4.json'),'utf8'));
const rows=[...hw.projects,...hw.physical_reference_projects];
const defs=[
 ['overview','Portfolio and reading guides','','Complete portfolio, master PDF and reading order for the private dossier.'],
 ['soldering','Soldering','00 - Soudure','One soldered kit; the existing recording remains distinct from a submission receipt.'],
 ['hw1','Homework 1','01 - HW1','Circuits on Paper — existing English PDF.'],
 ['hw2','Homework 2','02 - HW2','Inputs, outputs and relationships — five Uno exercises.'],
 ['hw3','Homework 3','03 - HW3','Distance, temperature and humidity — two Uno exercises.'],
 ['hw4','Homework 4','04 - HW4','LCD, shift register and Pressure Within.'],
 ['midterm','Midterm — The Storm Within','05 - Midterm - The Storm Within','Wearable cloud — precompiled Uno effects; C3 microphone interface is a physical reference.'],
 ['final','Final — CORAIL','06 - Final - CORAIL','Existing project documentation; ESP32-WROVER and S3 are not simulated here.'],
 ['administration','Course administration / submission register','07 - Suivi administratif','English reading guides, the 16-item Canvas submission register, evidence checklist and official blank forms. Recorded submission status remains distinct from the existence of project files.'],
 ['flash-panic','Exploratory — Flash Panic','08 - Exploratory projects/01 - Flash Panic','Archived pitch, concept and source evidence. This study was not selected as the documented Midterm or Final.'],
 ['light-follower','Exploratory — Light follower robot','08 - Exploratory projects/02 - Light follower robot','Archived robot concept and source evidence. The overview distinguishes proposed behavior from recorded checks.'],
 ['chained-drone','Exploratory — Chained drone','08 - Exploratory projects/03 - Chained drone','Restrained-drone concept, commissioning branches and recorded software checks; motor movement and lift are not established.'],
 ['jardin-ia','Exploratory — Jardin IA','08 - Exploratory projects/04 - Jardin IA','Animated flower concept and fabrication references. Gestures and motion are preanimated; no physical or AI simulation is claimed.'],
 ['iris','Exploratory — IRIS','08 - Exploratory projects/05 - IRIS','Digital triptych prototype, firmware, CAD and recorded emulation. Physical assembly, loaded motion and exhibition documentation remain pending.'],
 ['review-drafts','Pitches and self-evaluations','09 - Pitches and self-evaluations','Complete English review drafts with proposed personal responses, plus editorial course feedback. Review and confirm personal statements before use.']
];
const names={'HW2-1A':'Alternating LEDs','HW2-1B':'Potentiometer-controlled alternation','HW2-2':'RGB colour mixing','HW2-3-PROXY-ADC-LDR':'Buzzer — explicit light ADC proxy','HW2-4':'Button toggle','HW3-1':'Ultrasonic range finder','HW3-2-PROXY-DHT22':'Thermometer — explicit DHT22 proxy','HW4-1-LCD':'16-pin parallel LCD','HW4-2-LED':'Eight LEDs / 74HC595','HW4-3-Pression':'Pressure Within','HW2-3-REFERENCE-PHYSIQUE-LDR':'Bare LDR — physical wiring reference','HW3-2-REFERENCE-PHYSIQUE-DHT11':'DHT11 — physical wiring reference'};
const proxy={'HW2-3-PROXY-ADC-LDR':'A second virtual knob injects A1 as a light-value proxy. It does not measure light. Actual bare-LDR wiring is provided separately.','HW3-2-PROXY-DHT22':'The simulation copy uses DHT22 because the available model does not implement DHT11. The actual DHT11 source remains unchanged.'};
const precompiled={};
async function addFirmware(relative,hexRelative){
 const vlx=JSON.parse(await fs.readFile(path.join(absoluteData,relative),'utf8'));if(vlx.boards.length!==1||vlx.boards[0].boardKind!=='arduino-uno')return;
 const files=vlx.fileGroups['group-'+vlx.boards[0].id].filter(f=>! /\.(txt|md)$/i.test(f.name));
 const hexPath=path.join(absoluteData,hexRelative);const hex=await fs.readFile(hexPath,'utf8');precompiled[fingerprint(files)]={hexPath,hexRelative,hexSha256:hash(hex),project:relative};
}
for(const r of hw.projects)if(r.hex_path)await addFirmware(r.path,r.hex_path);
const mid='05 - Midterm - The Storm Within/07 - Velxio/';
await addFirmware(mid+'01-Simulation-fonctionnelle.vlx',mid+'Firmware/StormWithinUno.ino.hex');
async function walk(dir){const result=[];for(const ent of await fs.readdir(dir,{withFileTypes:true})){if(ent.name.startsWith('.')||['_build','node_modules','__pycache__'].includes(ent.name))continue;const p=path.join(dir,ent.name);if(ent.isDirectory())result.push(...await walk(p));else if(ent.isFile())result.push(p);}return result.sort();}
const assignments=[];
const reading=await readingContent(absoluteData,{supplementalRoot:process.env.VIS147A_READER_CONTENT_ROOT||path.resolve(project,'..')});
const administrativeFiles=new Set(['START HERE.txt','Submission checklist.txt','Administrative tracking.json','Supporting documents/Canvas submission register.txt','Supporting documents/Official requirements and evidence checklist.txt','Supporting documents/Syllabus summary (no private access details).txt','Modeles officiels vierges/ProjectPitchForm.docx','Modeles officiels vierges/ProjectPitchForm.md','Modeles officiels vierges/SelfEvaluationForm.docx','Modeles officiels vierges/SelfEvaluationForm.md']);
for(const [id,title,folder,description] of defs){
 const exploratory=folder.startsWith('08 - '),drafts=id==='review-drafts',administrative=id==='administration';
 const files=folder?await walk(path.join(absoluteData,folder)):['00 - VIS147A Portfolio - Amelie Thai.pdf','00 - START HERE.txt','00 - OUVRIR.html'].map(name=>path.join(absoluteData,name));
 let selected=files.filter(p=>administrative?administrativeFiles.has(path.relative(path.join(absoluteData,folder),p).split(path.sep).join('/')):(exploratory||drafts||!folder)||(/\.(mov|mp4|jpg|jpeg|png|webp|pdf)$/i.test(p)&&! /Original supporting files|Depot|Reference mecanique|Controle archive|Direction artistique|Sources CAO|Schema complet.*\.png/i.test(p)));
 if(!exploratory&&!drafts&&folder)selected=selected.slice(0,40);
 selected.sort((a,b)=>Number(!/Technical overview|START HERE|READ FIRST/.test(a))-Number(!/Technical overview|START HERE|READ FIRST/.test(b))||a.localeCompare(b));
 const media=selected.map((p,i)=>{
  const relative=path.relative(absoluteData,p);return{id:id+'-media-'+i,name:exploratory?path.relative(path.join(absoluteData,folder),p):path.basename(p).replace('ProjectPitchForm','Official Project Pitch Form').replace('SelfEvaluationForm','Official Self-Evaluation Form'),kind:drafts?'editorial_review_draft':administrative?'technical_document':exploratory?(/(?:Photographs|Photographies)\/.*\.(?:jpe?g|heic)$/i.test(p)?'physical_photograph':/Technical overview/.test(p)?'technical_document':'archived_exploratory_source'):/Captures Velxio/.test(p)?'actual_ui_capture':/\.(mov|mp4)$/i.test(p)?'real_recording':/\.pdf$/i.test(p)?'technical_document':/Captures extraites|_frame_|poster/i.test(p)?'video_still':/Impression 3D|Fusion|Rendus/i.test(p)?'cad_render':/Photographs|Photographies/i.test(p)?'physical_photograph':'existing_image',url:url(relative)};
 });
 const projects=rows.filter(r=>r.path.startsWith(folder+'/')).map(r=>({id:r.id,name:names[r.id]||r.id,url:url(r.path),kind:r.purpose==='physical_wiring_reference_not_simulation'?'physical_reference':r.id.includes('PROXY')?'explicit_proxy':'uno_simulation',sourcePath:r.source_path,proxy:proxy[r.id]||'',precompiled:!!r.hex_path}));
 if(id==='midterm')projects.push({id:'midterm-uno',name:'Animated rainbow / three-second storm — Uno',url:url(mid+'01-Simulation-fonctionnelle.vlx'),kind:'explicit_proxy',proxy:'A0 is an explicit microphone-pulse proxy, 0 → 615 → 0. No acoustic or C3 simulation is claimed.',precompiled:true},{id:'midterm-physical',name:'Uno + C3 microphone — physical wiring reference',url:url(mid+'02-Reference-physique.vlx'),kind:'physical_reference',proxy:'C3 and I2S microphone are not emulated. Do not Run this multi-board reference.',precompiled:false});
 if(id==='final')projects.push({id:'corail-physical',name:'CORAIL — WROVER + S3 physical wiring reference',url:url('06 - Final - CORAIL/07 - Velxio/CORAIL-Reference-physique-NON-SIMULEE.vlx'),kind:'physical_reference',proxy:'ESP32-WROVER, S3, camera inference and the physical light system are not emulated. Do not Run this reference.',precompiled:false});
 if(id==='overview')for(const relative of ['08 - Exploratory projects/00 - Exploratory appendix - English.pdf','08 - Exploratory projects/00 - READ FIRST - English.txt','08 - Exploratory projects/Source inventory.json'])media.push({id:id+'-media-'+media.length,name:path.basename(relative),kind:'technical_document',url:url(relative)});
 if(id==='overview')media.push({id:'complete-private-archive',name:'Complete private dossier — ZIP archive',kind:'private_archive',url:'/vis147a/files/Downloads/VIS147A-complete-private.zip'});
 const downloads=(administrative?selected:files).map(p=>({name:path.relative(path.join(absoluteData,folder),p).split(path.sep).join('/'),url:url(path.relative(absoluteData,p))}));
 assignments.push({id,title,folder,description,media,projects,files:downloads,reading:reading[id]||null});
}
await fs.mkdir(output,{recursive:true,mode:0o700});
await fs.writeFile(path.join(output,'catalog.json'),JSON.stringify({assignments,runtime:{available:true,precompiledAvailable:true,compileAvailable:false}},null,2),{mode:0o600});
await fs.writeFile(path.join(output,'precompiled.json'),JSON.stringify(precompiled,null,2),{mode:0o600});
console.log(JSON.stringify({assignmentCount:assignments.length,projectCount:assignments.flatMap(x=>x.projects).length,precompiledUno: Object.keys(precompiled).length,privateDataWritten:true}));
