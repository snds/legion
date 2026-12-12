struct Params {
  camera: vec4f,
  forward: vec4f,
  right: vec4f,
  up: vec4f,
  sun: vec4f,
  viewport: vec4f,
  options: vec4f,
  weather: vec4f,
  materialOrigin: vec4f,
}
@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var geology: texture_2d<f32>;
@group(0) @binding(2) var population: texture_2d<f32>;
@group(0) @binding(3) var noiseVolume: texture_3d<f32>;
@group(0) @binding(4) var weatherMap: texture_2d<f32>;
@group(0) @binding(5) var linearRepeat: sampler;

const PI: f32 = 3.14159265359;
const R: f32 = 6371.0;
const BETA_R: vec3f = vec3f(0.0058, 0.0135, 0.0331);
const BETA_M: vec3f = vec3f(0.003);
struct AirResult { light:vec3f, transmission:vec3f }

fn sphericalUV(n: vec3f) -> vec2f {
  return vec2f(atan2(n.z,n.x)/(2.0*PI)+0.5, asin(clamp(n.y,-1.0,1.0))/PI+0.5);
}
fn atlas(n: vec3f) -> vec4f {
  let size = vec2i(textureDimensions(geology));
  let pixel = sphericalUV(n)*vec2f(size)-0.5;
  let a = vec2i(floor(pixel)); let f = fract(pixel);
  let x0 = ((a.x % size.x)+size.x)%size.x;
  let x1 = (x0+1)%size.x; let y0 = clamp(a.y,0,size.y-1); let y1=clamp(a.y+1,0,size.y-1);
  return mix(mix(textureLoad(geology,vec2i(x0,y0),0),textureLoad(geology,vec2i(x1,y0),0),f.x),mix(textureLoad(geology,vec2i(x0,y1),0),textureLoad(geology,vec2i(x1,y1),0),f.x),f.y);
}
fn noise(p:vec3f)->f32 {
  let cell=floor(p-0.5);let f=fract(p-0.5);let eased=f*f*(3.0-2.0*f);
  return textureSampleLevel(noiseVolume,linearRepeat,(cell+eased+0.5)/64.0,0.0).r;
}
fn detail(n:vec3f,h:f32)->f32 {
  let p=n*R;
  let land=smoothstep(0.02,0.5,h-params.options.x);
  let relief=0.12+min(max(h,0.0),5.0)*0.16;
  return land*(relief*((noise(p*0.13)-0.5)*1.1+(noise(p*0.53)-0.5)*0.3)+(noise(p*2.1)-0.5)*0.012+(noise(p*15.0)-0.5)*0.0012);
}
fn terrain(n:vec3f)->f32 {let h=atlas(n).r;return h+detail(n,h);}
// Filter only shading detail. Collision and visible geometry retain one field.
fn shadingHeight(n:vec3f,footprint:f32)->f32 {
  let h=atlas(n).r;let p=n*R;
  let land=smoothstep(0.02,0.5,h-params.options.x);
  let relief=0.12+min(max(h,0.0),5.0)*0.16;
  let a=(noise(p*0.13)-0.5)*1.1*(1.0-smoothstep(1.0,5.0,footprint));
  let b=(noise(p*0.53)-0.5)*0.3*(1.0-smoothstep(0.25,1.3,footprint));
  let c=(noise(p*2.1)-0.5)*0.012*(1.0-smoothstep(0.06,0.3,footprint));
  let d=(noise(p*15.0)-0.5)*0.0012*(1.0-smoothstep(0.008,0.045,footprint));
  return h+land*(relief*(a+b)+c+d);
}
// The difference of radii is rationalized to preserve metre-scale clearance.
fn altitude(local:vec3f)->f32 {
  let base=R+params.camera.w;
  return params.camera.w+(dot(local,local)+2.0*dot(params.camera.xyz,local))/(length(params.camera.xyz+local)+base);
}
fn sphere(rd:vec3f,level:f32)->vec2f {
  let b=dot(params.camera.xyz,rd);
  let c=(params.camera.w-level)*(2.0*R+params.camera.w+level);
  let d=b*b-c;
  if(d<0.0){return vec2f(1e8,-1e8);}
  let q=sqrt(d);return vec2f(-b-q,-b+q);
}
fn traceGround(rd:vec3f)->vec2f {
  let bounds=sphere(rd,12.0+params.options.x);
  if(bounds.y<0.0 || bounds.x>bounds.y){return vec2f(-1.0,0.0);}
  var t=max(0.0,bounds.x); var previous=t; var previousD=1.0;
  let maxT=min(bounds.y,60000.0);
  for(var i=0;i<180;i++){
    let local=rd*t; let n=normalize(params.camera.xyz+local);
    let h=max(terrain(n),params.options.x);
    let d=altitude(local)-h;
    let tolerance=max(0.0002,t*params.forward.w/params.viewport.y*0.35);
    if(d<tolerance){
      if(d<0.0 && i>0){
        var lo=previous;var hi=t;var dlo=previousD;var dhi=d;
        for(var refinement=0;refinement<7;refinement++){
          let candidate=mix(lo,hi,clamp(dlo/(dlo-dhi),0.15,0.85));
          let probe=rd*candidate;let direction=normalize(params.camera.xyz+probe);
          let residual=altitude(probe)-max(terrain(direction),params.options.x);
          if(residual>0.0){lo=candidate;dlo=residual;}else{hi=candidate;dhi=residual;}
        }
        t=mix(lo,hi,clamp(dlo/(dlo-dhi),0.0,1.0));
      }
      return vec2f(t,f32(i));
    }
    previous=t; previousD=d;
    // A height field is not a signed-distance field. Expand the search along
    // shallow rays, then refine every detected sign crossing above.
    t+=max(max(tolerance*0.5,d*0.72),t*0.075);
    if(t>maxT){break;}
  }
  return vec2f(-1.0,0.0);
}
fn cloudWeather(n:vec3f)->vec4f {
  var uv=sphericalUV(n);
  uv.x+=params.viewport.w*0.000035*(0.6+sin(n.y*7.0));
  uv.y=clamp(uv.y,0.002,0.998);
  return textureSampleLevel(weatherMap,linearRepeat,uv,0.0);
}
fn cloudDensity(p:vec3f)->f32 {
  let h=length(p)-R-params.options.x;
  if(h<1.2 || h>11.5){return 0.0;}
  let n=normalize(p); let w=cloudWeather(n);
  let coverage=w.r;
  let top=mix(3.4,10.8,w.g);
  let shape=smoothstep(1.2,1.8,h)*(1.0-smoothstep(top-1.3,top,h));
  if(shape<=0.0 || coverage<0.1){return 0.0;}
  let drift=vec3f(params.viewport.w*0.017,0.0,params.viewport.w*0.009);
  let q=p*0.011+n*(h*0.9)+drift;
  let footprint=max(0.02,params.camera.w*params.forward.w/params.viewport.y*2.0);
  let fineWeight=1.0-smoothstep(2.0,18.0,footprint);
  let microWeight=1.0-smoothstep(0.2,2.0,footprint);
  let base=noise(q)*0.64+noise(q*3.03)*0.26+mix(0.5,noise(q*9.13),fineWeight)*0.1+(noise(q*96.3)-0.5)*0.07*microWeight;
  let erosion=mix(0.5,noise(q*24.3),fineWeight)*0.09;
  return max(0.0,base-(1.0-coverage)*0.91-erosion)*shape*1.2;
}
fn cloudShadow(p:vec3f)->f32 {
  if(params.options.y<0.5){return 1.0;}
  let n=normalize(p);let mu=dot(n,params.sun.xyz);
  if(mu<0.02){return 1.0;}
  let t=max(0.0,(3.0+params.options.x-(length(p)-R))/max(mu,0.08));
  let cover=cloudDensity(p+params.sun.xyz*t);
  return exp(-cover*4.0);
}
fn groundColor(rd:vec3f,t:f32)->vec3f {
  let p=params.camera.xyz+rd*t;let n=normalize(p);let data=atlas(n);
  let h=terrain(n);let depth=max(0.0,params.options.x-h);let ocean=h<params.options.x;
  let mu=dot(n,params.sun.xyz);
  if(params.options.w>0.5 && params.options.w<1.5){
    let id=floor(data.a); let color=0.45+0.35*cos(vec3f(0.0,2.1,4.2)+id*2.39996);
    let b=fract(data.a);return color*(0.3+0.7*max(mu,0.0)) + select(vec3f(0.0),vec3f(0.7,0.14,0.025),b>0.04&&b<0.16)*0.5;
  }
  if(params.options.w>1.5 && params.options.w<2.5){
    let deep=mix(vec3f(0.035,0.31,0.42),vec3f(0.004,0.009,0.045),clamp(depth/8.0,0.0,1.0));
    let land=mix(vec3f(0.17,0.3,0.13),vec3f(0.8,0.76,0.64),clamp(h/8.0,0.0,1.0));
    let contour=pow(0.5+0.5*cos((h-params.options.x)*PI*4.0),28.0)*0.06;
    return select(land,deep,ocean)+contour;
  }
  if(params.options.w>2.5){return mix(vec3f(0.04,0.19,0.42),vec3f(0.65,0.14,0.035),clamp((data.b+25.0)/65.0,0.0,1.0))*(0.5+data.g*0.5);}
  let tangent=normalize(cross(n,select(vec3f(0.0,1.0,0.0),vec3f(1.0,0.0,0.0),abs(n.y)>0.95)));
  let bitangent=cross(n,tangent);
  let footprint=max(0.0001,t*params.forward.w/params.viewport.y*2.0/max(0.12,abs(dot(n,rd))));
  let eps=max(0.006,min(12.0,footprint));
  let nA=normalize(p+tangent*eps);let nB=normalize(p+bitangent*eps);
  let a=shadingHeight(nA,footprint);let b=shadingHeight(nB,footprint);
  let normalH=shadingHeight(n,footprint);
  var normal=normalize(n-tangent*(a-normalH)/eps-bitangent*(b-normalH)/eps);
  if(t<1.0){
    // CPU wraps the global origin before float conversion; local metre detail
    // never receives a five-million-unit float coordinate.
    let materialP=params.materialOrigin.xyz+rd*t*900.0;
    let center=noise(materialP);
    let bumpA=noise(materialP+tangent*0.22)-center;
    let bumpB=noise(materialP+bitangent*0.22)-center;
    normal=normalize(normal-(tangent*bumpA+bitangent*bumpB)*(1.0-smoothstep(0.05,1.0,t))*(1.0-smoothstep(0.0002,0.001,footprint))*0.8);
  }
  var albedo=vec3f(0.0); var color=vec3f(0.0);
  if(ocean){
    let ripple=noise(p*4.0+vec3f(params.viewport.w*0.1));
    normal=normalize(n+tangent*(ripple-0.5)*0.025);
    // Only the first tens of metres are optically visible.
    let shallow=exp(-depth*35.0);
    albedo=mix(vec3f(0.003,0.012,0.027),vec3f(0.015,0.095,0.087),shallow);
    let halfV=normalize(params.sun.xyz-rd);
    let fresnel=0.02+0.98*pow(1.0-clamp(dot(normal,-rd),0.0,1.0),5.0);
    let spec=pow(max(dot(normal,halfV),0.0),420.0)*12.0*fresnel*max(mu,0.0);
    color=albedo*(max(mu,0.0)*2.3+0.02)+vec3f(1.0,0.92,0.77)*spec;
  }else{
    let moisture=data.g;let temp=data.b;
    albedo=mix(vec3f(0.23,0.16,0.085),vec3f(0.027,0.067,0.035),smoothstep(0.22,0.65,moisture));
    let rock=smoothstep(1.1,4.8,h)+clamp((1.0-dot(n,normal))*1.4,0.0,0.6);
    albedo=mix(albedo,vec3f(0.18,0.16,0.13),clamp(rock,0.0,1.0));
    let snow=(1.0-smoothstep(-11.0,-4.0,temp-(h-data.r)*6.5))*smoothstep(0.4,0.85,dot(n,normal));
    albedo=mix(albedo,vec3f(0.69,0.75,0.79),snow);
    let grain=1.0+(noise(p*70.0)-0.5)*0.35*(1.0-smoothstep(0.3,3.0,t))*(1.0-smoothstep(0.003,0.012,footprint));
    albedo*=grain;
    let shadow=cloudShadow(p);
    color=albedo*(max(dot(normal,params.sun.xyz),0.0)*2.2*shadow+max(mu,0.0)*0.04);
    if(params.options.z>0.5 && mu<0.08){
      let light=textureSampleLevel(population,linearRepeat,sphericalUV(n),0.0);
      let dayMask=1.0-smoothstep(-0.12,0.02,mu);
      let micro=noise(p*9.0);let urban=max(0.15,smoothstep(0.43,0.62,micro));
      color+=light.rgb*dayMask*urban*2.8;
    }
  }
  return color;
}
fn sunTransmittance(p:vec3f)->vec3f {
  let height=max(0.0,length(p)-R);let mu=dot(normalize(p),params.sun.xyz);
  let cutoff=-sqrt(max(0.0,1.0-R*R/dot(p,p)));
  if(mu<cutoff){return vec3f(0.0);}
  let airMass=1.0/max(0.07,mu+0.12);
  return exp(-(BETA_R*8.0*exp(-height/8.0)+BETA_M*1.2*exp(-height/1.2))*airMass);
}
fn integrateAir(rd:vec3f,groundT:f32)->AirResult {
  let hit=sphere(rd,90.0+params.options.x);
  var start=max(0.0,hit.x);let end=min(hit.y,select(60000.0,groundT,groundT>=0.0));
  if(start>=end){return AirResult(vec3f(0.0),vec3f(1.0));}
  let steps=16;let ds=(end-start)/f32(steps);
  var transmission=vec3f(1.0);var light=vec3f(0.0);
  let mu=dot(rd,params.sun.xyz);
  let phaseR=3.0/(16.0*PI)*(1.0+mu*mu);
  let g=0.76;let phaseM=(1.0-g*g)/(4.0*PI*pow(1.0+g*g-2.0*g*mu,1.5));
  for(var i=0;i<steps;i++){
    let distance=start+(f32(i)+0.5)*ds;
    let local=rd*distance;let p=params.camera.xyz+local;
    let h=max(0.0,altitude(local)-params.options.x);
    let densityR=exp(-h/8.0);let densityM=exp(-h/1.2);
    let extinction=BETA_R*densityR+BETA_M*densityM;
    let segment=exp(-extinction*ds);
    let scatter=(BETA_R*densityR*phaseR+BETA_M*densityM*phaseM)*sunTransmittance(p)*2.2;
    light+=transmission*scatter*(1.0-segment)/max(extinction,vec3f(1e-6));
    transmission*=segment;
  }
  return AirResult(light,transmission);
}
fn atmosphere(rd:vec3f,groundT:f32,background:vec3f)->vec3f {
  let air=integrateAir(rd,groundT);
  return background*air.transmission+air.light;
}
fn clouds(rd:vec3f,groundT:f32,background:vec3f)->vec3f {
  if(params.options.y<0.5 || params.options.w>0.5){return background;}
  let outer=sphere(rd,11.5+params.options.x);let inner=sphere(rd,1.2+params.options.x);
  var begin=max(0.0,outer.x);var end=min(outer.y,select(60000.0,groundT,groundT>=0.0));
  if(params.camera.w<1.2+params.options.x){begin=max(begin,inner.y);}
  else if(inner.x>begin){end=min(end,inner.x);}
  if(end<=begin){return background;}
  let count=i32(params.viewport.z);let ds=(end-begin)/f32(count);
  var trans=1.0;var light=vec3f(0.0);var weightedDepth=0.0;
  let mu=dot(rd,params.sun.xyz);let phase=0.6+pow(max(mu,0.0),8.0)*2.0;
  for(var i=0;i<64;i++){
    if(i>=count || trans<0.012){break;}
    let t=begin+(f32(i)+0.5)*ds;let p=params.camera.xyz+rd*t;
    let density=cloudDensity(p);
    if(density>0.001){
      let shadow=cloudDensity(p+params.sun.xyz*1.8)*3.5;
      let sunT=sunTransmittance(p);
      let h=length(p)-R;
      let indirect=vec3f(0.18,0.24,0.32)*max(dot(normalize(p),params.sun.xyz)+0.15,0.0);
      var incoming=vec3f(1.0,0.96,0.9)*sunT*exp(-shadow*0.95)*phase*1.55+indirect;
      // Localized convective pulses are inside the scattering volume.
      let weather=cloudWeather(normalize(p));
      let cell=floor(p/95.0);let phaseCell=fract(sin(dot(cell,vec3f(13.1,47.7,29.3)))*431.43);
      let tick=fract(params.viewport.w*0.17+phaseCell);
      let pulse=exp(-pow((tick-0.025)*160.0,2.0))+0.4*exp(-pow((tick-0.05)*230.0,2.0));
      let lightning=pulse*smoothstep(0.69,0.9,weather.g)*smoothstep(0.65,0.95,phaseCell)*(1.0-smoothstep(5.0,9.0,h));
      incoming+=vec3f(0.5,0.65,1.0)*lightning*4.0;
      let absorbed=1.0-exp(-density*ds*1.35);
      weightedDepth+=trans*absorbed*t;
      light+=trans*absorbed*incoming;trans*=1.0-absorbed;
    }
  }
  if(trans>0.9999){return background;}
  let cloudDepth=weightedDepth/(1.0-trans);
  let foreground=integrateAir(rd,cloudDepth);
  return max(vec3f(0.0),background-foreground.light)*trans+foreground.light+light*foreground.transmission;
}
fn film(c:vec3f)->vec3f {
  let x=max(c,vec3f(0.0));
  let mapped=(x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14);
  return pow(clamp(mapped,vec3f(0.0),vec3f(1.0)),vec3f(1.0/2.2));
}
@fragment fn main(@location(0) uv:vec2f)->@location(0) vec4f {
  let xy=(uv*2.0-1.0)*vec2f(params.viewport.x/params.viewport.y,-1.0);
  let rd=normalize(params.forward.xyz+params.right.xyz*xy.x*params.forward.w+params.up.xyz*xy.y*params.forward.w);
  let ground=traceGround(rd);
  if(params.weather.w>0.5 && ground.x>=0.0){
    let n=normalize(params.camera.xyz+rd*ground.x);
    return vec4f(vec3f(dot(n,params.sun.xyz)*0.5+0.5),1.0);
  }
  var color=vec3f(0.00008,0.00010,0.00015);
  if(ground.x>=0.0){color=groundColor(rd,ground.x);}
  color=atmosphere(rd,ground.x,color);
  color=clouds(rd,ground.x,color);
  return vec4f(film(color*params.sun.w),1.0);
}
