export const RADIUS=6371;
export const clamp=(x,a,b)=>Math.max(a,Math.min(b,x));
export const length=v=>Math.hypot(...v);
export const normalize=v=>{const l=length(v);return v.map(x=>x/l);};
export const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
export const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
export const radial=(lat,lon)=>[Math.cos(lat)*Math.cos(lon),Math.sin(lat),Math.cos(lat)*Math.sin(lon)];
export function basis(lat,lon,pitch,yaw){
  const n=radial(lat,lon),east=[-Math.sin(lon),0,Math.cos(lon)];
  const north=cross(east,n);
  const heading=north.map((v,i)=>v*Math.cos(yaw)+east[i]*Math.sin(yaw));
  const forward=heading.map((v,i)=>v*Math.cos(pitch)-n[i]*Math.sin(pitch));
  const right=normalize(cross(n,forward));
  const up=normalize(cross(forward,right));return {n,forward,right,up};
}
export class PlanetCamera {
  constructor(heightAt){
    this.heightAt=heightAt;this.lat=.28;this.lon=.7;this.altitude=19000;
    this.pitch=1.56;this.yaw=0;this.fov=42;this.path=null;this.pose='orbit';
  }
  ground(){return this.heightAt(this.lat,this.lon);}
  setPose(name,landing){
    this.path=null;this.pose=name;
    if(landing){this.lat=landing.lat;this.lon=landing.lon;}
    this.yaw=landing?.yaw??.45;this.fov=42;
    const ground=this.ground();
    if(name==='orbit'){this.altitude=19000;this.pitch=1.56;}
    if(name==='limb'){this.altitude=450;this.pitch=.26;this.fov=54;}
    if(name==='night'){this.altitude=10500;this.pitch=1.56;}
    if(name==='weather'){this.altitude=Math.max(ground+15,20);this.pitch=.12;this.fov=60;}
    if(name==='surface'){this.altitude=ground+.008;this.pitch=.12;this.fov=66;}
  }
  startDescent(now){
    this.path={start:now,duration:25,from:Math.max(19000,this.altitude)};
    this.pose='descent';this.pitch=1.56;
  }
  update(now){
    if(this.path){
      const u=clamp((now-this.path.start)/this.path.duration,0,1);
      const ease=u*u*(3-2*u);const ground=this.ground();
      this.altitude=ground+Math.exp(Math.log(this.path.from)*(1-ease)+Math.log(.008)*ease);
      this.pitch=1.56*(1-ease)+.12*ease;
      this.fov=42+24*ease;
      if(u>=1){this.path=null;this.pose='surface';}
    }
    this.lat=clamp(this.lat,-Math.PI/2+.0001,Math.PI/2-.0001);
    this.lon=((this.lon+Math.PI)%(2*Math.PI)+2*Math.PI)%(2*Math.PI)-Math.PI;
    this.altitude=Math.max(this.ground()+.002,this.altitude);
  }
  vectors(){const b=basis(this.lat,this.lon,this.pitch,this.yaw);return {...b,position:b.n.map(v=>v*(RADIUS+this.altitude))};}
}
