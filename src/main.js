import {init,surface,effect,frameLoop,sampler,timer} from 'vgpu';
import shader from './planet.wgsl?raw';
import './style.css';
import {setupUI} from './ui.js';
import {sampleWorld,makeRandom} from './world.js';
import {createNoise,detailHeight} from './noise.js';
import {Weather} from './weather.js';
import {chooseLanding} from './landing.js';
import {PlanetCamera,radial,normalize,clamp} from './camera.js';

const query=new URLSearchParams(location.search);
const state={seed:query.get('seed')||'1847',mode:query.get('mode')||'natural',clouds:true,inhabited:true,animate:!query.has('static'),quality:query.get('quality')||'balanced',seaLevel:0,sunAngle:35,timeScale:1};
const quality={performance:{scale:.62,steps:16},balanced:{scale:.85,steps:24},high:{scale:1,steps:40}};
const canvas=document.getElementById('planet');
let gpu,screen,renderer,world,weather,noise,worldTexture,lightTexture,weatherTexture,noiseTexture;
let generationId=0,worker=null,running=false,simulationTime=0,lastFrame=0,lastWeather=0,lastUI=0,gpuMs=null;
const frames=[],gpuFrames=[],errors=[];const keys=new Set();
const camera=new PlanetCamera((lat,lon)=>{
  if(!world)return 0;
  const h=sampleWorld(world,lat,lon).elevation;
  return Math.max(state.seaLevel,h+detailHeight(noise,radial(lat,lon),h,state.seaLevel));
});
let sunDirection=normalize([1,.3,1]);

const ui=setupUI({regenerate,setMode,setPose,setOption,descend,exportWorld,initialState:state});
ui.setBusy('Preparing the planetary renderer');

function texture(label,size,format,data,dimension='2d'){
  const tex=gpu.device.createTexture({label,size,format,dimension,usage:['texture_binding','copy_dst','copy_src']});
  upload(tex,data);return tex;
}
function upload(tex,data){
  const bytes=tex.format==='rgba32float'?16:tex.format==='r8unorm'?1:4;
  gpu.device.gpu.queue.writeTexture({texture:tex.gpu},data,{bytesPerRow:tex.size[0]*bytes,rowsPerImage:tex.size[1]},tex.size);
}
function resize(){
  if(!screen)return;const q=quality[state.quality]||quality.balanced;
  const dpr=Math.min(devicePixelRatio,1.5);
  screen.resize([Math.max(1,Math.round(innerWidth*dpr*q.scale)),Math.max(1,Math.round(innerHeight*dpr*q.scale))]);
}
function setMode(mode){if(['natural','plates','depth','climate'].includes(mode))state.mode=mode;ui.update({mode:state.mode});}
function setOption(key,value){
  if(key==='quality'){state.quality=quality[value]?value:'balanced';resize();}
  else if(['clouds','inhabited','animate'].includes(key))state[key]=Boolean(value);
  else if(key==='seaLevel'){state.seaLevel=clamp(Number(value),-3,3);if(weather)weather.seaLevel=state.seaLevel;}
  else if(key==='timeScale')state.timeScale=clamp(Number(value),0,20);
  else if(key==='sunAngle'){state.sunAngle=Number(value);positionSun();}
}
function positionSun(night=false){
  const n=radial(camera.lat,camera.lon),east=[-Math.sin(camera.lon),0,Math.cos(camera.lon)];
  const s=night?-.55:Math.cos(state.sunAngle*Math.PI/180);
  sunDirection=normalize(n.map((v,i)=>v*s+east[i]*(night?.9:-.8)+[0,.25,0][i]));
}
function setPose(pose){
  if(!world)return;camera.setPose(pose,world.landing);positionSun(pose==='night');
  ui.update({pose,phase:pose});frames.length=0;gpuFrames.length=0;
}
function descend(){if(!world)return;camera.startDescent(performance.now()/1000);ui.update({phase:'descent'});}
function exportWorld(){
  if(!world)return;
  const payload={format:'planet-lab-world-v1',seed:state.seed,radiusKm:6371,options:state,stats:world.stats,plates:world.plates,landing:world.landing,measurement:metrics(),limitations:['Reduced plate kinematics, not mantle convection or validated geodynamics.','Reduced moisture advection, not a forecasting model.','Surface microrelief is procedural, without erosion or full surface assets.']};
  const url=URL.createObjectURL(new Blob([JSON.stringify(payload,null,2)],{type:'application/json'}));
  const link=document.createElement('a');link.href=url;link.download=`planet-${state.seed}.json`;link.click();URL.revokeObjectURL(url);
}
async function regenerate(seed){
  const id=++generationId;state.seed=String(seed);ui.setBusy('Forming tectonic plates and ocean basins');
  worker?.terminate();worker=new Worker(new URL('./world-worker.js',import.meta.url),{type:'module'});
  const generated=await new Promise((resolve,reject)=>{
    worker.onmessage=({data})=>{
      if(data.type==='progress'){ui.setBusy(data.message||'Generating world');return;}
      if(data.type==='error'){reject(new Error(data.message||data.error));return;}
      resolve(data.world||data);
    };
    worker.onerror=e=>reject(new Error(e.message));
    worker.postMessage({type:'generate',options:{seed:state.seed,width:2048,height:1024,plateCount:18}});
  });
  if(id!==generationId)return;worker.terminate();worker=null;
  const old=[worldTexture,lightTexture,weatherTexture,noiseTexture];
  world=generated;world.landing=chooseLanding(world);noise=createNoise(Math.floor(makeRandom(state.seed)()*4294967295)||1);
  weather=new Weather(world,noise);weather.seaLevel=state.seaLevel;
  worldTexture=texture('geology-rgba32',[world.width,world.height],'rgba32float',world.data);
  lightTexture=texture('settlement-emission',[world.width,world.height],'rgba8unorm',world.lights);
  noiseTexture=texture('volume-noise',[64,64,64],'r8unorm',noise.data,'3d');
  weatherTexture=texture('weather-fields',[weather.width,weather.height],'rgba8unorm',weather.data);
  const bindings={geology:worldTexture,population:lightTexture,noiseVolume:noiseTexture,weatherMap:weatherTexture};
  if(renderer)renderer.set(bindings);
  await gpu.device.queue.flush();old.forEach(x=>x?.destroy());
  simulationTime=0;lastWeather=0;setPose(query.get('pose')||'orbit');
  ui.setWorld({...world.stats,seed:state.seed,plateCount:world.plates.length});
  ui.update({seed:state.seed,verification:'Scientific fidelity needs review'});
  window.planetLab.ready=Boolean(renderer);
}
function params(){
  const b=camera.vectors(),q=quality[state.quality]||quality.balanced;
  return {materialOrigin:[...b.position.map(v=>((v*900)%64+64)%64),0],camera:[...b.position,camera.altitude],forward:[...b.forward,Math.tan(camera.fov*Math.PI/360)],right:[...b.right,0],up:[...b.up,0],sun:[...sunDirection,1.0],viewport:[...screen.size,q.steps,simulationTime],options:[state.seaLevel,Number(state.clouds),Number(state.inhabited),['natural','plates','depth','climate'].indexOf(state.mode)],weather:[weather?.hours||0,0,0,Number(query.get('debug')||0)]};
}
function quantile(a,p){if(!a.length)return null;const s=a.slice().sort((a,b)=>a-b);return s[Math.min(s.length-1,Math.floor(s.length*p))];}
function metrics(){
  const a=gpu?.device.adapterInfo;
  return {seed:state.seed,pose:camera.pose,mode:state.mode,altitude:camera.altitude,clearance:camera.altitude-camera.ground(),lat:camera.lat,lon:camera.lon,phase:camera.path?'descent':camera.pose,frameMs:quantile(frames,.5),p95:quantile(frames,.95),p99:quantile(frames,.99),fps:frames.length?1000/quantile(frames,.5):null,gpuMs,gpuP95:quantile(gpuFrames,.95),resolution:screen?.size,quality:state.quality,weatherHours:weather?.hours,weatherSteps:weather?.steps,adapter:a?{vendor:a.vendor,architecture:a.architecture,device:a.device,description:a.description}:null,sampleCount:frames.length,errors:[...errors]};
}
function move(dt){
  if(!keys.size||!world)return;
  camera.path=null;
  const speed=Math.max(.0005,(camera.altitude-camera.ground())*.55)*(keys.has('Shift')?5:1);
  const step=speed*dt/(6371+camera.altitude);
  const forward=Number(keys.has('w'))-Number(keys.has('s')),side=Number(keys.has('d'))-Number(keys.has('a'));
  camera.lat+=(forward*Math.cos(camera.yaw)-side*Math.sin(camera.yaw))*step;
  camera.lon+=(forward*Math.sin(camera.yaw)+side*Math.cos(camera.yaw))*step/Math.max(.1,Math.cos(camera.lat));
  camera.altitude+=(Number(keys.has('e'))-Number(keys.has('q')))*speed*dt;
}
function bindCamera(){
  let drag=null;
  canvas.addEventListener('pointerdown',e=>{drag={x:e.clientX,y:e.clientY};canvas.setPointerCapture(e.pointerId);canvas.focus();camera.path=null;});
  canvas.addEventListener('pointermove',e=>{
    if(!drag)return;const dx=e.clientX-drag.x,dy=e.clientY-drag.y;drag={x:e.clientX,y:e.clientY};
    if(camera.altitude>1000&&!e.shiftKey){camera.lon-=dx*.004;camera.lat+=dy*.004;}
    else{camera.yaw+=dx*.004;camera.pitch=clamp(camera.pitch+dy*.003,-1.4,1.56);}
  });
  canvas.addEventListener('pointerup',()=>drag=null);canvas.addEventListener('pointercancel',()=>drag=null);
  canvas.addEventListener('wheel',e=>{
    e.preventDefault();camera.path=null;const ground=camera.ground();
    const clearance=clamp((camera.altitude-ground)*Math.exp(e.deltaY*.0018),.002,120000);
    camera.altitude=ground+clearance;
    if(clearance<300&&camera.pitch>1.2)camera.pitch=clamp(.15+Math.log10(clearance+1)*.27,-.04,1.56);
  },{passive:false});
  window.addEventListener('keydown',e=>{if(['INPUT','SELECT','TEXTAREA'].includes(e.target.tagName))return;keys.add(e.key.length===1?e.key.toLowerCase():e.key);});
  window.addEventListener('keyup',e=>keys.delete(e.key.length===1?e.key.toLowerCase():e.key));
  window.addEventListener('blur',()=>keys.clear());
  window.addEventListener('resize',resize);
}
window.planetLab={ready:false,state,camera,metrics,setPose,setMode,setOption,descend,regenerate,
  resetMetrics(){frames.length=0;gpuFrames.length=0;},
  getWorld:()=>world,getWeather:()=>weather,getParams:params,
  setTime(t){simulationTime=t;},
  setDescentProgress(u){camera.startDescent(0);camera.update(clamp(u,0,1)*25);camera.path=null;},
  snapshot:()=>({metrics:metrics(),world:world?.stats}),
};

try{
  if(!navigator.gpu)throw new Error('This experiment needs WebGPU. Open it in a current Chrome, Edge, or Safari with WebGPU enabled.');
  const adapter=await navigator.gpu.requestAdapter({powerPreference:'high-performance'});
  if(!adapter)throw new Error('No WebGPU graphics adapter is available in this browser.');
  const features=adapter.features.has('timestamp-query')?['timestamp-query']:[];
  gpu=await init({powerPreference:'high-performance',requiredFeatures:features});
  gpu.onError(error=>{errors.push(error.message||String(error));ui.setError(error.message||String(error));console.error(error);});
  screen=surface(gpu,canvas,{autoResize:false,size:[innerWidth,innerHeight],alphaMode:'opaque'});resize();
  await regenerate(state.seed);
  renderer=effect(gpu,shader,{label:'planet-ray-traversal',set:{params:params(),geology:worldTexture,population:lightTexture,noiseVolume:noiseTexture,weatherMap:weatherTexture,linearRepeat:sampler(gpu,{addressModeU:'repeat',addressModeV:'repeat',addressModeW:'repeat',minFilter:'linear',magFilter:'linear'})}});
  ui.setBusy('Compiling atmosphere, terrain and volumetric clouds');
  await renderer.compile({colors:[navigator.gpu.getPreferredCanvasFormat()]});ui.setBusy(null);window.planetLab.ready=true;
  const gpuTimer=features.length?timer(gpu):null;
  gpuTimer?.onResults(spans=>{gpuMs=spans.planet;if(Number.isFinite(gpuMs)){gpuFrames.push(gpuMs);if(gpuFrames.length>600)gpuFrames.shift();}});
  bindCamera();running=true;lastFrame=performance.now();
  frameLoop(gpu,f=>{
    if(!running)return;
    const now=performance.now(),delta=now-lastFrame;lastFrame=now;
    if(delta>0&&delta<1000){frames.push(delta);if(frames.length>600)frames.shift();}
    const dt=Math.min(delta/1000,.05);
    if(state.animate){simulationTime+=dt*state.timeScale;lastWeather+=dt*state.timeScale;
      if(lastWeather>=1){weather.step(.2);upload(weatherTexture,weather.data);lastWeather-=1;}}
    move(dt);camera.update(now/1000);renderer.set({params:params()});
    f.pass({target:screen,...(gpuTimer?{timer:gpuTimer.span('planet')}:{})},p=>p.draw(renderer));
    if(now-lastUI>350){ui.update({...metrics(),options:state});lastUI=now;}
  });
}catch(error){errors.push(error.message);ui.setError(error);console.error(error);}
