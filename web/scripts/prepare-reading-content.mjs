import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import {execFile} from 'node:child_process';
import {promisify} from 'node:util';
import os from 'node:os';

// Extraction logic only. Source prose is read from the private dossier at catalog
// preparation time and is never embedded in this public module.
const run = promisify(execFile);
const MAX_TEXT_BYTES = 8 * 1024 * 1024;
const VOID = new Set(['area','base','br','col','embed','hr','img','input','link','meta','param','source','track','wbr']);
const OMIT = new Set(['script','style','nav','form','input','button','iframe','object','embed','template','noscript','link','meta']);
const ALLOWED = new Set(['article','section','header','div','p','h1','h2','h3','h4','h5','h6','strong','b','em','i','small','span','code','pre','blockquote','ul','ol','li','dl','dt','dd','table','thead','tbody','tfoot','tr','th','td','caption','figure','figcaption','img','video','source','a','details','summary','br','hr','sub','sup']);
const escape = value => String(value).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;').replaceAll("'",'&#39;');
const unescape = value => String(value).replace(/&#(x[0-9a-f]+|\d+);/gi,(_,n)=>String.fromCodePoint(n[0].toLowerCase()==='x'?parseInt(n.slice(1),16):Number(n))).replace(/&(amp|lt|gt|quot|apos|nbsp);/g,(_,n)=>({amp:'&',lt:'<',gt:'>',quot:'"',apos:"'",nbsp:' '}[n]));
const sha = text => crypto.createHash('sha256').update(text).digest('hex');
const fileUrl = relative => '/vis147a/files/'+relative.split('/').map(encodeURIComponent).join('/');

function localPath(value, sourcePath='00 - OUVRIR.html') {
  if (!value || /[\u0000-\u001f\\]/.test(value)) return null;
  const input=unescape(String(value)).trim();
  if (/^[a-z][a-z\d+.-]*:/i.test(input) || input.startsWith('//')) return null;
  const hash=input.indexOf('#'), fragment=hash<0?'':input.slice(hash);
  const withoutHash=hash<0?input:input.slice(0,hash);
  const question=withoutHash.indexOf('?');
  let decoded;
  try { decoded=decodeURIComponent(question<0?withoutHash:withoutHash.slice(0,question)); }
  catch { return null; }
  const relative=path.posix.normalize(decoded.startsWith('/')?decoded.slice(1):path.posix.join(path.posix.dirname(sourcePath),decoded||path.posix.basename(sourcePath)));
  if (relative==='..'||relative.startsWith('../')||path.posix.isAbsolute(relative)) return null;
  return {relative,fragment};
}

function safeUrl(value,sourcePath,media=false) {
  if (!media && /^https:\/\//i.test(unescape(value||''))) return unescape(value);
  const resolved=localPath(value,sourcePath);
  if (!resolved) return null;
  // Folder URLs in the offline index are filesystem navigation, not hosted files.
  if (!media&&!path.posix.extname(resolved.relative)) return null;
  return fileUrl(resolved.relative)+resolved.fragment;
}

function parseHtml(source) {
  const root={tag:'root',attrs:{},children:[]}, stack=[root];
  const tokens=source.match(/<!--[\s\S]*?-->|<![^>]*>|<\/?[a-zA-Z][^>]*>|[^<]+|</g)||[];
  for (const token of tokens) {
    if (token.startsWith('<!--')||token.startsWith('<!')) continue;
    const close=/^<\/([\w:-]+)/.exec(token);
    if (close) { const name=close[1].toLowerCase(); let i=stack.length-1;while(i>0&&stack[i].tag!==name)i--;if(i>0)stack.length=i;continue; }
    const open=/^<([\w:-]+)([\s\S]*?)\/?\s*>$/.exec(token);
    if (!open) { stack.at(-1).children.push({text:token});continue; }
    const attrs={};
    for (const m of open[2].matchAll(/([^\s=/>]+)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>]+)))?/g))attrs[m[1].toLowerCase()]=m[2]??m[3]??m[4]??'';
    const node={tag:open[1].toLowerCase(),attrs,children:[]};stack.at(-1).children.push(node);
    if(!VOID.has(node.tag)&&!token.endsWith('/>'))stack.push(node);
  }
  return root;
}
function find(node,predicate) { if(predicate(node))return node;for(const child of node.children||[]){const result=find(child,predicate);if(result)return result;}return null; }
function all(node,predicate) { const found=[];if(predicate(node))found.push(node);for(const child of node.children||[])found.push(...all(child,predicate));return found; }
function textOf(node) { return unescape(node.text??(node.children||[]).map(textOf).join(' ')).replace(/\s+/g,' ').trim(); }
function renderNode(node,sourcePath='00 - OUVRIR.html') {
  if ('text' in node) return escape(unescape(node.text));
  if (OMIT.has(node.tag)) return '';
  const inner=(node.children||[]).map(child=>renderNode(child,sourcePath)).join('');
  if (!ALLOWED.has(node.tag)) return inner;
  const attrs=[];
  if (node.attrs.class&&/^[a-zA-Z\d_\- ]{1,200}$/.test(node.attrs.class))attrs.push(`class="${escape(node.attrs.class)}"`);
  if (node.tag==='a') {
    const href=safeUrl(node.attrs.href,sourcePath);if(!href)return inner;
    attrs.push(`href="${escape(href)}"`);if(href.startsWith('https:'))attrs.push('rel="noopener noreferrer"');
  }
  if (node.tag==='img'||node.tag==='source') {
    const src=safeUrl(node.attrs.src,sourcePath,true);if(!src)return '';
    attrs.push(`src="${escape(src)}"`);
    if(node.tag==='img')attrs.push(`alt="${escape(unescape(node.attrs.alt||''))}"`,'loading="lazy"');
    if(node.tag==='source'&&/^(?:video|audio)\/[\w.+-]+$/.test(node.attrs.type||''))attrs.push(`type="${escape(node.attrs.type)}"`);
  }
  if (node.tag==='video') {
    attrs.push('controls','preload="none"');const poster=safeUrl(node.attrs.poster,sourcePath,true);if(poster)attrs.push(`poster="${escape(poster)}"`);
  }
  if ((node.tag==='th'||node.tag==='td')&&/^\d{1,2}$/.test(node.attrs.colspan||''))attrs.push(`colspan="${node.attrs.colspan}"`);
  const start=`<${node.tag}${attrs.length?' '+attrs.join(' '):''}>`;
  return VOID.has(node.tag)?start:start+inner+`</${node.tag}>`;
}

function inlineMarkdown(source,sourcePath) {
  const fragments=[];
  const reserve=html=>`\u0000${fragments.push(html)-1}\u0000`;
  let text=source.replace(/`([^`]+)`/g,(_,code)=>reserve(`<code>${escape(code)}</code>`));
  text=text.replace(/!\[([^\]]*)\]\(([^\n]+)\)/g,(_,alt,target)=>{const src=safeUrl(target,sourcePath,true);return src?reserve(`<img loading="lazy" src="${escape(src)}" alt="${escape(alt)}">`):escape(alt);});
  text=text.replace(/\[([^\]]+)\]\(([^\n]+)\)/g,(_,label,target)=>{const href=safeUrl(target,sourcePath);return href?reserve(`<a href="${escape(href)}">${escape(label)}</a>`):label;});
  text=escape(text).replace(/\*\*([^*]+)\*\*/g,'<strong>$1</strong>').replace(/\*([^*]+)\*/g,'<em>$1</em>');
  return text.replace(/\u0000(\d+)\u0000/g,(_,n)=>fragments[Number(n)]);
}

function markdownHtml(source,sourcePath) {
  const lines=source.replace(/\r\n/g,'\n').split('\n'), body=[], metadata=[];
  let destination=body, paragraph=[], list=[], code=null, firstTitle='', table=[];
  const flushParagraph=()=>{if(paragraph.length){destination.push('<p>'+inlineMarkdown(paragraph.join(' '),sourcePath)+'</p>');paragraph=[];}};
  const flushList=()=>{if(list.length){destination.push('<ul>'+list.map(s=>'<li>'+inlineMarkdown(s,sourcePath)+'</li>').join('')+'</ul>');list=[];}};
  const flushTable=()=>{if(table.length){const rows=table.map(line=>line.trim().replace(/^\||\|$/g,'').split('|').map(v=>v.trim())).filter(row=>!row.every(v=>/^:?-+:?$/.test(v)));destination.push('<table>'+rows.map((row,i)=>'<tr>'+row.map(v=>`<${i===0?'th':'td'}>${inlineMarkdown(v,sourcePath)}</${i===0?'th':'td'}>`).join('')+'</tr>').join('')+'</table>');table=[];}};
  const flush=()=>{flushParagraph();flushList();flushTable();};
  for(const line of lines){
    if(line.startsWith('```')){flush();if(code===null)code=[];else{destination.push('<pre><code>'+escape(code.join('\n'))+'</code></pre>');code=null;}continue;}
    if(code!==null){code.push(line);continue;}
    const heading=/^(#{1,6})\s+(.+)$/.exec(line);
    if(heading){flush();const label=heading[2].trim();if(/^OFFICIAL FORM COVERAGE|^SOURCE LEDGER|^EXISTING ENGLISH TEXT\s*\//i.test(label))destination=metadata;if(!firstTitle&&heading[1].length===1){firstTitle=label;continue;}const level=Math.min(6,heading[1].length+1);destination.push(`<h${level}>${inlineMarkdown(label,sourcePath)}</h${level}>`);continue;}
    if(/^\*(?:REVIEW DRAFT\.|VERBATIM EXISTING TEXT\.)/.test(line.trim())){flush();metadata.push('<p class="source-note">'+inlineMarkdown(line.trim(),sourcePath)+'</p>');continue;}
    if(!line.trim()){flush();continue;}
    if(/^\|.*\|\s*$/.test(line)){flushParagraph();flushList();table.push(line);continue;}
    if(/^[-*]\s+/.test(line)){flushParagraph();flushTable();list.push(line.replace(/^[-*]\s+/,''));continue;}
    flushList();flushTable();
    if(/^!\[/.test(line.trim())){flushParagraph();destination.push('<figure>'+inlineMarkdown(line.trim(),sourcePath)+'</figure>');continue;}
    paragraph.push(line.trim());
  }
  flush();if(code)destination.push('<pre><code>'+escape(code.join('\n'))+'</code></pre>');
  return {title:firstTitle,bodyHtml:body.join('\n'),metadataHtml:metadata.join('\n')};
}

function textHtml(source) {
  return source.replace(/\r\n/g,'\n').trim().split(/\n\s*\n/).map(block=>{
    const lines=block.split('\n').map(s=>s.trim()).filter(Boolean);
    if(lines.length===1&&lines[0].length<110&&/^[A-Z\d][A-Z\d\s/():,.-]+$/.test(lines[0]))return '<h3>'+escape(lines[0])+'</h3>';
    return '<p>'+lines.map(line=>/^https:\/\/\S+$/.test(line)?`<a href="${escape(line)}">${escape(line)}</a>`:escape(line)).join('<br>')+'</p>';
  }).join('\n');
}

function splitTextMetadata(source) {
  const lines=source.replace(/\r\n/g,'\n').split('\n');let split=lines.findIndex(line=>/^(?:PROVENANCE|SOURCE LEDGER|CREDITS|ARCHIVE|READING ORDER|SUBMISSION STATUS)\s*$/.test(line.trim()));
  if(split<0)split=lines.length;
  return {bodyHtml:textHtml(lines.slice(0,split).join('\n')),metadataHtml:textHtml(lines.slice(split).join('\n'))};
}

export async function readingContent(dataRoot,{supplementalRoot}={}) {
  const root=await fs.realpath(dataRoot);
  const records=new Map();
  async function read(relative,{optional=false}={}) {
    const target=path.resolve(root,relative);if(!target.startsWith(root+path.sep))throw new Error('Reading source is outside the dossier.');
    let actual,info;
    try{actual=await fs.realpath(target);info=await fs.stat(actual);}catch(error){if(optional&&error.code==='ENOENT')return null;throw error;}
    if(!actual.startsWith(root+path.sep)||!info.isFile()||info.size>MAX_TEXT_BYTES)throw new Error('Reading source must be a bounded dossier file.');
    const bytes=await fs.readFile(actual);records.set(relative,{path:relative,label:path.basename(relative),url:fileUrl(relative),sha256:sha(bytes)});return bytes.toString('utf8');
  }
  async function document(relative,title,attribution='Existing English document') {
    const source=await read(relative);const result=relative.endsWith('.md')?markdownHtml(source,relative):splitTextMetadata(source);
    return {title:title||result.title||source.split('\n')[0],bodyHtml:result.bodyHtml,metadataHtml:result.metadataHtml,sourcePath:relative,attribution};
  }
  async function pdfDocument(relative,title,fallbackPath) {
    const target=path.resolve(root,relative);const bytes=await fs.readFile(target);records.set(relative,{path:relative,label:path.basename(relative),url:fileUrl(relative),sha256:sha(bytes)});
    try{
      const tools=[process.env.VIS147A_PDFTOTEXT,'pdftotext',path.join(os.homedir(),'.cache','codex-runtimes','codex-primary-runtime','dependencies','native','poppler','poppler','bin','pdftotext')].filter(Boolean);
      let stdout,problem;
      for(const executable of tools){try{({stdout}=await run(executable,['-layout',target,'-'],{encoding:'utf8',maxBuffer:MAX_TEXT_BYTES,timeout:15000}));break;}catch(error){problem=error;}}
      if(stdout===undefined)throw problem;
      const pages=stdout.split('\f').filter(p=>p.trim());
      return {title,bodyHtml:pages.map((page,i)=>'<section class="source-page" data-source-page="'+(i+1)+'">'+textHtml(page)+'</section>').join('\n'),metadataHtml:'',sourcePath:relative,attribution:'Existing English PDF text; original layout is preserved in the linked PDF'};
    }catch(error){
      if(!fallbackPath)return {title,bodyHtml:'',metadataHtml:'',sourcePath:relative,attribution:'Existing PDF; inline extraction unavailable, original document preserved'};
      const article=await document(fallbackPath,title,'Existing English narrative source; original PDF remains available');article.sourcePdfPath=relative;return article;
    }
  }

  const offlinePath='00 - OUVRIR.html';
  const tree=parseHtml(await read(offlinePath));
  const section=id=>find(tree,node=>node.attrs?.id===id);
  const sectionHtml=id=>{const node=section(id);return node?renderNode(node,offlinePath):'';};
  const sourceReference=relative=>records.get(relative)||{path:relative,label:path.basename(relative),url:fileUrl(relative)};
  const result={};
  const add=(id,title,bodyHtml,articles=[],metadataHtml='',extraSources=[])=>{
    const paths=[offlinePath,...articles.map(a=>a.sourcePath),...extraSources];
    result[id]={title,bodyHtml,metadataHtml,articles,sources:[...new Set(paths)].map(sourceReference)};
  };

  const start=await document('00 - START HERE.txt','Portfolio reading guide');
  const canonicalMaster='00 - VIS147A Portfolio - Amelie Thai.pdf';
  let coverFigures=all(section('sommaire')||{children:[]},node=>node.tag==='figure').slice(0,2);
  if(coverFigures.length<2){
    const photoFigure=node=>node.tag==='figure'&&Boolean(find(node,child=>child.tag==='img'));
    coverFigures=[find(section('midterm-photographs')||section('midterm')||{children:[]},photoFigure),find(section('final')||{children:[]},photoFigure)].filter(Boolean);
  }
  const heroFigures=coverFigures.map(node=>renderNode(node,offlinePath)).join('');
  const overviewBody='<p>A portfolio of electronic artworks and coursework by Amélie Thai for VIS 147A, Fall 2026.</p><p>Read the projects, follow their development, and view the original photographs, recordings, drawings, and written work.</p><div class="grid hero">'+heroFigures+'</div>';
  const overviewMetadata='<h3>'+escape(start.title)+'</h3>'+start.bodyHtml+start.metadataHtml+'<p><a href="'+escape(fileUrl('_audit/portfolio.json'))+'">Read the portfolio audit</a></p>';
  add('overview','VIS 147A - Amélie Thai',overviewBody,[],overviewMetadata,[canonicalMaster,start.sourcePath,'_audit/portfolio.json']);
  result.overview.primarySourcePath=canonicalMaster;
  result.overview.primarySourceUrl=fileUrl(canonicalMaster);
  const solder=await document('00 - Soudure/Supporting documents/Assignment and submission record.txt','Soldering record');
  add('soldering','Soldering',sectionHtml('soudure'),[solder]);
  const hw1Path='01 - HW1/Thai_Amelie_VIS147A_HW1.pdf';
  // The student's image-only scan is the primary work. Preserve it as drawings;
  // do not turn a generated reading reference or guessed OCR into their answer.
  const hw1Bytes=await fs.readFile(path.join(root,hw1Path));records.set(hw1Path,{path:hw1Path,label:'Original Homework 1 scan',url:fileUrl(hw1Path),sha256:sha(hw1Bytes)});
  const hw1Pages=['01 - HW1/Scan previews/Page 1.png','01 - HW1/Scan previews/Page 2.png'];
  const hw1Body='<p>The original two-page scan is the primary Homework 1 document. The pages below preserve the drawings and written answers; the PDF retains the original scan.</p>'+hw1Pages.map((relative,index)=>'<figure><img loading="lazy" src="'+escape(fileUrl(relative))+'" alt="Original Homework 1 scan, page '+(index+1)+'"><figcaption>Original Homework 1 scan — page '+(index+1)+'.</figcaption></figure>').join('');
  add('hw1','Homework 1 / Circuits on Paper',hw1Body,[],sectionHtml('hw1'),[hw1Path,...hw1Pages]);
  result.hw1.primarySourcePath=hw1Path;
  result.hw1.primarySourceUrl=fileUrl(hw1Path);
  add('hw2','Homework 2',sectionHtml('hw2'),[],(await document('02 - HW2/Supporting documents/Velxio guide.txt')).bodyHtml,['02 - HW2/Supporting documents/Velxio guide.txt']);
  add('hw3','Homework 3',sectionHtml('hw3'),[await document('03 - HW3/Supporting documents/Wiring and implementation notes.txt','Wiring and implementation notes')]);
  add('hw4','Homework 4',sectionHtml('hw4'),[await document('04 - HW4/Supporting documents/Homework 4 submission text.txt','Homework 4 submission text','Existing English submission text, preserved without new personal prose')]);

  const draftRoot='09 - Pitches and self-evaluations';
  const draftNames=(await fs.readdir(path.join(root,draftRoot))).filter(name=>/^0[1-5] - .*\.md$/.test(name)).sort();
  if(draftNames.length!==5)throw new Error('Expected four project-response documents and one course-feedback document.');
  const drafts=[];
  for(const name of draftNames)drafts.push(await document(draftRoot+'/'+name,undefined,name.startsWith('05')?'Assistant':''));
  const mid=await document('05 - Midterm - The Storm Within/Operation and physical checks - English.txt','Operation and physical checks');
  const midAssembly=await document('05 - Midterm - The Storm Within/Printing and assembly - English.txt','Printing and assembly');
  const midWiring=await document('05 - Midterm - The Storm Within/Current wiring - English.txt','Current wiring');
  const completeWiring='05 - Midterm - The Storm Within/07 - Velxio/Complete wiring - Velxio.jpg';
  const wiringNode={tag:'figure',attrs:{},children:[{tag:'a',attrs:{href:completeWiring},children:[{tag:'img',attrs:{src:completeWiring,alt:'Complete wiring — Velxio'},children:[]}]},{tag:'figcaption',attrs:{},children:[{text:'Complete wiring — Velxio'}]}]};
  const midNode=section('midterm');let wiringReplaced=false;
  for(const figure of all(midNode||{children:[]},node=>node.tag==='figure')){
    const image=find(figure,node=>node.tag==='img');
    if(image&&(/Schema_physique|A3|schematic|wiring/i.test(image.attrs.src||'')||/A3|schematic|wiring/i.test(textOf(find(figure,node=>node.tag==='figcaption')||{text:''})))){figure.attrs={};if(wiringReplaced){figure.tag='div';figure.children=[];}else{figure.children=wiringNode.children;wiringReplaced=true;}}
  }
  add('midterm','The Storm Within',sectionHtml('midterm')+(wiringReplaced?'':renderNode(wiringNode,offlinePath))+sectionHtml('midterm-photographs'),[...drafts.slice(0,2)],midWiring.bodyHtml+midWiring.metadataHtml+mid.bodyHtml+midAssembly.bodyHtml,[midWiring.sourcePath,completeWiring]);
  const finalPaper=await pdfDocument('06 - Final - CORAIL/02 - Dossier et presentation/CORAIL - Final Paper.pdf','CORAIL - Final Paper','06 - Final - CORAIL/02 - Dossier et presentation/Sources du dossier existant/paper-storytelling-copy.md');
  const finalTechnical=await document('06 - Final - CORAIL/Engineering reference - English.txt','CORAIL engineering reference');
  const finalWiring=await document('06 - Final - CORAIL/Current wiring - English.txt','CORAIL current wiring');
  add('final','CORAIL',sectionHtml('final')+sectionHtml('corail-reference'),[finalPaper,...drafts.slice(2,4)],finalWiring.bodyHtml+finalWiring.metadataHtml+finalTechnical.bodyHtml,[finalWiring.sourcePath]);

  const exploratory=section('exploratory');
  for(const [id,folder,label] of [['flash-panic','01 - Flash Panic','Flash Panic'],['light-follower','02 - Light follower robot','Light follower robot'],['chained-drone','03 - Chained drone','Chained drone'],['jardin-ia','04 - Jardin IA','Jardin IA'],['iris','05 - IRIS','IRIS']]){
    const normalize=s=>s.toLowerCase().replace(/[^a-z\d]/g,'');
    const node=all(exploratory||{children:[]},n=>n.tag==='article').find(n=>normalize(textOf(find(n,k=>k.tag==='h3')||{text:''}))===normalize(label));
    const article=await document('08 - Exploratory projects/'+folder+'/Technical overview - English.txt',label+' - Technical overview');
    add(id,label,node?renderNode(node,offlinePath):'', [article]);
  }
  add('review-drafts','Pitches, self-evaluations and course feedback','',drafts);
  if(supplementalRoot){
    let supplemental;
    try{supplemental=await fs.realpath(supplementalRoot);}catch(error){if(error.code==='ENOENT')return result;throw error;}
    async function supplement(name){
      const candidate=path.join(supplemental,name);
      try{const actual=await fs.realpath(candidate);if(!actual.startsWith(supplemental+path.sep))throw new Error('Supplemental reading source is outside its root.');const info=await fs.stat(actual);if(!info.isFile()||info.size>MAX_TEXT_BYTES)throw new Error('Supplemental reading source is not a bounded file.');return JSON.parse(await fs.readFile(actual,'utf8'));}catch(error){if(error.code==='ENOENT')return null;throw error;}
    }
    const homework=await supplement('homework-reader-notes.json');
    const supplementedAssignments=new Set();
    for(const circuit of homework?.circuits||[]){
      const id=String(circuit.id||'').toLowerCase().split('-')[0];
      if(!['hw2','hw3','hw4'].includes(id)||typeof circuit.text!=='string')continue;
      const node=all(section(id)||{children:[]},n=>n.tag==='article').find(n=>{const tag=find(n,k=>k.tag==='span'&&String(k.attrs?.class||'').split(' ').includes('tag'));return tag&&String(circuit.id).toUpperCase().startsWith(textOf(tag).toUpperCase());});
      if(node){const heading=node.children.findIndex(child=>child.tag==='h3');node.children.splice(heading<0?0:heading+1,0,{tag:'p',attrs:{class:'source-prose'},children:[{text:circuit.text}]});supplementedAssignments.add(id);}
      else result[id].bodyHtml+='<article class="reading-circuit-note"><h3>'+escape(circuit.heading||circuit.id)+'</h3>'+textHtml(circuit.text)+'</article>';
    }
    for(const id of supplementedAssignments)result[id].bodyHtml=sectionHtml(id);
    const exploratoryNotes=await supplement('exploratory-reader-content.json');
    for(const article of exploratoryNotes?.articles||[]){
      const assignmentId=article.id==='light-follower-robot'?'light-follower':article.id;
      if(!['flash-panic','light-follower','chained-drone','jardin-ia','iris'].includes(assignmentId))continue;
      const parts=[];
      const media=entry=>{
        const relative=entry?.display_package_path;if(typeof relative!=='string')return '';
        const resolved=localPath(relative,offlinePath);if(!resolved)return '';
        const src=fileUrl(resolved.relative),caption=escape(entry.caption||entry.alt||'');
        return '<figure><img loading="lazy" src="'+escape(src)+'" alt="'+escape(entry.alt||entry.caption||'')+'"><figcaption>'+caption+'</figcaption></figure>';
      };
      parts.push(media(article.hero));
      if(typeof article.intro==='string')parts.push('<p>'+escape(article.intro)+'</p>');
      for(const block of article.sections||[]){parts.push('<section><h3>'+escape(block.title||block.id)+'</h3>');for(const paragraph of block.paragraphs||[])if(typeof paragraph==='string')parts.push('<p>'+escape(paragraph)+'</p>');parts.push('</section>');}
      for(const entry of article.secondary_media||[])parts.push(media(entry));
      // Preserve the full source guide, not just its shorter reader treatment.
      result[assignmentId].metadataHtml+=result[assignmentId].articles.map(a=>'<h3>'+escape(a.title)+'</h3>'+a.bodyHtml+a.metadataHtml).join('');
      result[assignmentId].articles=[];
      result[assignmentId].bodyHtml=parts.join('\n');
      for(const relative of article.source_package_paths||[])if(typeof relative==='string'&&!result[assignmentId].sources.some(s=>s.path===relative))result[assignmentId].sources.push(sourceReference(relative));
    }
  }
  return result;
}
