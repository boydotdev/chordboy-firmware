// Render deskmat.svg to a print PDF (900 x 400 mm, fonts embedded) and PNG previews.
const {chromium}=await import(process.env.PLAYWRIGHT_MODULE||'playwright');
import fs from 'node:fs';
const src=process.env.SVG||new URL('./deskmat.svg',import.meta.url).pathname;
const svg=fs.readFileSync(src,'utf8'); const base=process.env.NAME||'chordboy-fm1-deskmat';
const html=`<!doctype html><html><head><style>@page{size:900mm 400mm;margin:0}html,body{margin:0;padding:0}svg{display:block}</style></head><body>${svg}</body></html>`;
const b=await chromium.launch(); const scale=Number(process.env.PX_PER_MM||4);
const p=await b.newPage({viewport:{width:Math.round(900*96/25.4),height:Math.round(400*96/25.4)},deviceScaleFactor:scale*25.4/96});
await p.setContent(html,{waitUntil:'load'});
const out=process.env.OUT||'.';
if(process.env.PDF!=='0') await p.pdf({path:`${out}/${base}.pdf`,width:'900mm',height:'400mm',printBackground:true});
await p.screenshot({path:`${out}/${base}.png`,fullPage:false});
await b.close(); console.log('rendered at',scale,'px/mm');
