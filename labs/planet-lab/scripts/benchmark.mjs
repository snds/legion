import {chromium} from 'playwright';
import {writeFile} from 'node:fs/promises';

const run=process.env.PLANET_EVIDENCE_RUN||'final';
if(!/^[a-z0-9-]+$/.test(run))throw new Error('Invalid evidence run name');
const browser=await chromium.launch({headless:false,args:['--enable-unsafe-webgpu','--ignore-gpu-blocklist']});
const page=await browser.newPage({viewport:{width:1920,height:1080},deviceScaleFactor:1});
const errors=[];page.on('pageerror',e=>errors.push(e.message));
await page.goto('http://127.0.0.1:5188/?static&quality=balanced');
await page.waitForFunction(()=>window.planetLab?.ready,undefined,{timeout:60000});
const report={date:new Date().toISOString(),browser:browser.version(),hardware:'Apple M3 Max / 30 GPU cores',viewport:[1920,1080],method:'Headed Chromium. 2s warmup, 4s rolling frame and GPU timestamp sample per pose. No screenshot or recording during measurements. Local desktop, other workloads not controlled.',poses:[],descent:[],errors};
for(const quality of ['balanced','performance']){
  await page.evaluate(q=>window.planetLab.setOption('quality',q),quality);
  for(const pose of ['orbit','limb','night','weather','surface']){
    await page.evaluate(p=>window.planetLab.setPose(p),pose);
    await page.waitForTimeout(2000);
    await page.evaluate(()=>window.planetLab.resetMetrics());
    await page.waitForTimeout(4000);
    const m=await page.evaluate(()=>window.planetLab.metrics());report.poses.push(m);
    console.log(quality,pose,'frame p95',m.p95.toFixed(2),'GPU p95',m.gpuP95?.toFixed(2),'ms',m.resolution);
  }
}
await page.evaluate(()=>{window.planetLab.setOption('quality','balanced');window.planetLab.setPose('orbit');window.planetLab.setOption('animate',true);});
await page.waitForTimeout(2000);
await page.evaluate(()=>{window.planetLab.resetMetrics();window.planetLab.descend();});
for(let i=0;i<27;i++){await page.waitForTimeout(1000);report.descent.push(await page.evaluate(()=>window.planetLab.metrics()));}
await writeFile(new URL('../evidence/'+run+'/performance.json',import.meta.url),JSON.stringify(report,null,2));
await browser.close();
if(errors.length)process.exitCode=1;
