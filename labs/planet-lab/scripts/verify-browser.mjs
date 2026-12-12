import {chromium} from 'playwright';
import {PNG} from 'pngjs';
import {mkdir,writeFile} from 'node:fs/promises';
const run=process.env.PLANET_EVIDENCE_RUN||'final';
if(!/^[a-z0-9-]+$/.test(run))throw new Error('Invalid evidence run name');
const out=new URL('../evidence/'+run+'/',import.meta.url).pathname;await mkdir(out,{recursive:true});
const browser=await chromium.launch({headless:false,args:['--enable-unsafe-webgpu','--ignore-gpu-blocklist']});
const page=await browser.newPage({viewport:{width:1920,height:1080},deviceScaleFactor:1});
const errors=[];page.on('pageerror',e=>errors.push(e.message));
await page.goto('http://127.0.0.1:5188/?static&quality=high');
await page.waitForFunction(()=>window.planetLab?.ready&&window.planetLab.metrics().sampleCount>60,{timeout:60000});
const report={date:new Date().toISOString(),browser:browser.version(),hardware:'Apple M3 Max, 30 GPU cores',viewport:[1920,1080],poses:[],checks:[],descent:[],errors};
for(const pose of ['orbit','limb','night','weather','surface']){
  await page.evaluate(pose=>window.planetLab.setPose(pose),pose);
  await page.waitForTimeout(1500);await page.evaluate(()=>window.planetLab.resetMetrics());await page.waitForTimeout(3500);
  await page.screenshot({path:`${out}/${pose}-1920.png`});
  report.poses.push(await page.evaluate(()=>window.planetLab.metrics()));
  console.log('POSE',pose,JSON.stringify(report.poses.at(-1)));
}
await page.evaluate(()=>{document.getElementById('interface').hidden=true;window.planetLab.setPose('night');window.planetLab.setOption('clouds',false);});await page.waitForTimeout(500);
const lit=await page.screenshot({path:out+'night-lights-on.png'});
await page.evaluate(()=>window.planetLab.setOption('inhabited',false));await page.waitForTimeout(500);
const unlit=await page.screenshot({path:out+'night-lights-off.png'});
const a=PNG.sync.read(lit),b=PNG.sync.read(unlit);let changed=0,positive=0;
for(let i=0;i<a.data.length;i+=4){const d=a.data[i]+a.data[i+1]+a.data[i+2]-b.data[i]-b.data[i+1]-b.data[i+2];if(Math.abs(d)>6)changed++;if(d>6)positive++;}
report.checks.push({name:'Inhabited switch removes visible night emission',passed:positive>100&&positive>changed*.9,changedPixels:changed,brighterWithInhabitants:positive});
await page.evaluate(()=>{window.planetLab.setOption('inhabited',true);window.planetLab.setOption('clouds',true);window.planetLab.setPose('orbit');});
for(const mode of ['plates','depth','climate']){
  await page.evaluate(mode=>window.planetLab.setMode(mode),mode);await page.waitForTimeout(350);await page.screenshot({path:`${out}/${mode}.png`});
}
await page.evaluate(()=>{window.planetLab.setMode('natural');document.getElementById('interface').hidden=false;window.planetLab.setPose('orbit');window.planetLab.setOption('animate',true);window.planetLab.resetMetrics();});
await page.exposeFunction('savePlanetVideo',async encoded=>writeFile(out+'descent-1920.webm',Buffer.from(encoded,'base64')));
await page.evaluate(()=>{
  const chunks=[];const stream=document.getElementById('planet').captureStream(30);
  const recorder=new MediaRecorder(stream,{mimeType:'video/webm;codecs=vp9',videoBitsPerSecond:12000000});
  recorder.ondataavailable=e=>{if(e.data.size)chunks.push(e.data);};
  recorder.onstop=async()=>{const blob=new Blob(chunks,{type:'video/webm'});const r=new FileReader();r.onload=async()=>{await window.savePlanetVideo(r.result.split(',')[1]);window.videoSaved=true;};r.readAsDataURL(blob);stream.getTracks().forEach(t=>t.stop());};
  window.planetRecorder=recorder;recorder.start();window.planetLab.descend();
});
for(let i=0;i<=25;i++){
  if(i)await page.waitForTimeout(1000);
  const sample=await page.evaluate(()=>window.planetLab.metrics());report.descent.push(sample);
  if([0,4,8,12,15,18,20,22,24,25].includes(i))await page.screenshot({path:`${out}/descent-${String(i).padStart(2,'0')}.png`});
}
await page.evaluate(()=>window.planetRecorder.stop());await page.waitForFunction(()=>window.videoSaved,undefined,{timeout:30000});
report.descentSummary=await page.evaluate(()=>window.planetLab.metrics());
report.checks.push({name:'Recorded descent maintains at least 2m ground clearance',passed:report.descent.every(m=>m.clearance>=.00199),minimumClearanceMetres:Math.min(...report.descent.map(m=>m.clearance))*1000});
report.checks.push({name:'Recorded descent ends at 8m ground clearance',passed:Math.abs(report.descent.at(-1).clearance-.008)<.00001});
report.checks.push({name:'Weather advanced during insertion',passed:report.descent.at(-1).weatherSteps>report.descent[0].weatherSteps});
await page.evaluate(()=>{window.planetLab.setOption('animate',false);window.planetLab.setPose('orbit');});
const first=await page.evaluate(()=>{const w=window.planetLab.getWorld();return {seed:w.stats.seed,sample:Array.from(w.data.slice(15000,15020)),generationMs:w.stats.generationMs,atlasMiB:w.stats.atlasMiB};});
await page.evaluate(()=>window.planetLab.regenerate('Betel-2718'));await page.waitForTimeout(1500);
const other=await page.evaluate(()=>Array.from(window.planetLab.getWorld().data.slice(15000,15020)));
report.checks.push({name:'A different seed changes the generated geology',passed:JSON.stringify(first.sample)!==JSON.stringify(other)});
await page.evaluate(()=>window.planetLab.regenerate('1847'));await page.waitForTimeout(1000);
const again=await page.evaluate(()=>Array.from(window.planetLab.getWorld().data.slice(15000,15020)));
report.checks.push({name:'Regenerating the original seed restores sampled geology',passed:JSON.stringify(first.sample)===JSON.stringify(again)});report.generation=first;
await page.setViewportSize({width:390,height:844});await page.waitForTimeout(500);await page.screenshot({path:out+'mobile.png'});
report.checks.push({name:'Mobile viewport has no horizontal overflow',passed:await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth)});
await writeFile(out+'report.json',JSON.stringify(report,null,2));
console.log('CHECKS',JSON.stringify(report.checks));console.log('DESCENT',JSON.stringify(report.descentSummary));
await browser.close();
if(errors.length||report.checks.some(c=>!c.passed))process.exitCode=1;
