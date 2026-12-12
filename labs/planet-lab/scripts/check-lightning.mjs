import {chromium} from 'playwright';
import {PNG} from 'pngjs';
import {writeFile,mkdir} from 'node:fs/promises';
const out=new URL('../evidence/lightning/',import.meta.url).pathname;
await mkdir(out,{recursive:true});
const browser=await chromium.launch({headless:false,args:['--enable-unsafe-webgpu','--ignore-gpu-blocklist']});
const page=await browser.newPage({viewport:{width:1920,height:1080},deviceScaleFactor:1});
await page.goto('http://127.0.0.1:5188/?static&quality=high');
await page.waitForFunction(()=>window.planetLab?.ready,undefined,{timeout:60000});
const storm=await page.evaluate(()=>{
  const lab=window.planetLab,w=lab.getWeather();let best=0;
  for(let i=1;i<w.width*w.height;i++)if(w.data[i*4+1]>w.data[best*4+1])best=i;
  const c=lab.camera;c.path=null;c.lat=((Math.floor(best/w.width)+.5)/w.height-.5)*Math.PI;c.lon=(((best%w.width)+.5)/w.width-.5)*2*Math.PI;c.altitude=25;c.pitch=1.56;c.yaw=0;c.fov=65;
  lab.setOption('sunAngle',120);lab.setOption('inhabited',false);document.getElementById('interface').hidden=true;
  return {lat:c.lat,lon:c.lon,convection:w.data[best*4+1]/255,altitudeKm:c.altitude};
});
const frames=[];let peak=null,quiet=null;
for(let i=0;i<40;i++){
  const t=i*.15;await page.evaluate(t=>window.planetLab.setTime(t),t);await page.waitForTimeout(80);
  const buffer=await page.screenshot();const png=PNG.sync.read(buffer);let sum=0;
  for(let j=0;j<png.data.length;j+=4)sum+=png.data[j]+png.data[j+1]+png.data[j+2];
  const sample={time:t,meanRGB:sum/(png.width*png.height*3)};frames.push(sample);
  if(!peak||sum>peak.sum)peak={sum,buffer,...sample};if(!quiet||sum<quiet.sum)quiet={sum,buffer,...sample};
}
await writeFile(out+'peak.png',peak.buffer);await writeFile(out+'quiet.png',quiet.buffer);
await writeFile(out+'report.json',JSON.stringify({storm,frames,peakTime:peak.time,quietTime:quiet.time,peakMean:peak.meanRGB,quietMean:quiet.meanRGB,note:'Frozen weather field; visual advection and internal lightning phase advance with shader time. Brightness difference alone does not isolate lightning. Inspect native paired images.'},null,2));
console.log(JSON.stringify({storm,peakTime:peak.time,quietTime:quiet.time,peakMean:peak.meanRGB,quietMean:quiet.meanRGB}));
await browser.close();
