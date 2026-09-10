import {sampleWorld,makeRandom} from './world.js';
import {sampleNoise} from './noise.js';
const clamp=(v,a=0,b=1)=>Math.max(a,Math.min(b,v));

/** Reduced moisture transport, condensation and precipitation on a spherical grid.
 * Time in simulated hours, angular winds in radians/hour. This is not a GCM.
 */
export class Weather {
  constructor(world,noise,width=256,height=128){
    this.width=width;this.height=height;this.hours=0;this.steps=0;this.seaLevel=0;
    const count=width*height;this.data=new Uint8Array(count*4);
    const random=makeRandom(String(world.stats.seed)+'weather');
    const systems=Array.from({length:7},()=>({lat:(random()>.5?1:-1)*(.28+random()*.6),lon:(random()-.5)*Math.PI*2,radius:.12+random()*.14,phase:random()*Math.PI*2}));
    this.humidity=new Float32Array(count);this.cloud=new Float32Array(count);
    this.temp=new Float32Array(count);this.heightField=new Float32Array(count);
    this.source=new Float32Array(count);this.next=new Float32Array(count);
    for(let y=0;y<height;y++)for(let x=0;x<width;x++){
      const lat=((y+.5)/height-.5)*Math.PI,lon=((x+.5)/width-.5)*Math.PI*2;
      const n=[Math.cos(lat)*Math.cos(lon),Math.sin(lat),Math.cos(lat)*Math.sin(lon)];
      const sample=sampleWorld(world,lat,lon),i=y*width+x;
      const p=n.map(v=>v*7);
      const large=sampleNoise(noise,...p)*.6+sampleNoise(noise,...p.map(v=>v*2.3))*.28+sampleNoise(noise,...p.map(v=>v*5))*.12;
      const front=Math.exp(-(Math.sin(lon*3+lat*9+large*6)**2)/.04);
      const tropical=Math.exp(-(((lat-.05)/.23)**2));
      let cyclone=0;
      for(const system of systems){
        let dl=lon-system.lon;dl=Math.atan2(Math.sin(dl),Math.cos(dl));
        const dx=dl*Math.cos(system.lat),dy=lat-system.lat,r=Math.hypot(dx,dy)/system.radius;
        if(r>2.8)continue;
        const spiral=.5+.5*Math.cos(Math.atan2(dy,dx)*2-r*8*Math.sign(system.lat)+system.phase);
        cyclone=Math.max(cyclone,Math.exp(-r*r*.6)*(.35+spiral*.65)*(1-Math.exp(-r*r*35)));
      }
      this.source[i]=clamp(.07+large*.35+front*.42+tropical*.08+cyclone*.62);
      this.humidity[i]=clamp(.2+this.source[i]*.92);
      this.cloud[i]=clamp(this.source[i]);
      this.temp[i]=sample.temperature??sample.temp??15;this.heightField[i]=sample.elevation??sample.height??0;
    }
    this.encode();
  }
  bilinear(array,x,y){
    const w=this.width,h=this.height;const ix=Math.floor(x),iy=Math.floor(y),fx=x-ix,fy=y-iy;
    const at=(a,b)=>array[clamp(b,0,h-1)*w+((a%w)+w)%w];
    return (at(ix,iy)*(1-fx)+at(ix+1,iy)*fx)*(1-fy)+(at(ix,iy+1)*(1-fx)+at(ix+1,iy+1)*fx)*fy;
  }
  step(dt=.2){
    if(!(dt>0&&dt<=.25))throw new Error('Weather timestep must be in (0, 0.25] simulated hours.');
    const w=this.width,h=this.height;
    for(let y=0;y<h;y++)for(let x=0;x<w;x++){
      const i=y*w+x,lat=((y+.5)/h-.5)*Math.PI,lon=(x/w-.5)*2*Math.PI;
      // Trade winds, mid-latitude westerlies, and hemispheric meridional cells.
      const zonal=.018*(-Math.cos(lat*6))+.006*Math.sin(lon*3+this.hours*.07);
      const meridional=.005*Math.sin(lat*6)+.004*Math.cos(lon*4+lat*3+this.hours*.05);
      const backX=x-zonal*dt*w/(2*Math.PI*Math.max(.15,Math.cos(lat)));
      const backY=y-meridional*dt*h/Math.PI;
      let moisture=this.bilinear(this.humidity,backX,backY);
      const ocean=this.heightField[i]<this.seaLevel,evaporation=ocean?clamp((this.temp[i]+5)/45)*.08:.008;
      const saturation=.53+clamp(this.temp[i]/40)*.2;
      const uplift=Math.max(0,this.heightField[i]-this.bilinear(this.heightField,backX,backY));
      const condensation=Math.max(0,moisture-saturation)*.5+uplift*.04;
      moisture+=dt*(evaporation-condensation*.6-.006);
      this.next[i]=clamp(moisture);
      const advectedCloud=this.bilinear(this.cloud,backX,backY);
      this.data[i*4+3]=Math.round(clamp(condensation*5)*255);
      this.source[i]=clamp(advectedCloud+dt*(condensation*.9-advectedCloud*.035));
    }
    [this.humidity,this.next]=[this.next,this.humidity];
    [this.cloud,this.source]=[this.source,this.cloud];
    this.hours+=dt;this.steps++;this.encode();
  }
  encode(){
    for(let i=0;i<this.cloud.length;i++){
      const convective=clamp((this.cloud[i]-.43)*2.0)*clamp((this.temp[i]+5)/25);
      this.data[i*4]=Math.round(this.cloud[i]*255);
      this.data[i*4+1]=Math.round(convective*255);
      this.data[i*4+2]=Math.round(this.humidity[i]*255);
    }
  }
}
