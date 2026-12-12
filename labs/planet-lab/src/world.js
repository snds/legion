/**
 * Deterministic, reduced terrestrial-planet model. Units are kilometres, radians,
 * degrees C and Myr. This is a kinematic construction, not a geodynamics solver.
 * Coordinates are right handed: [cos(lat)cos(lon), sin(lat), cos(lat)sin(lon)].
 */
export const PLANET_RADIUS_KM = 6371;
const PI = Math.PI;
const TAU = 2 * PI;
const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));
const smooth = (a, b, x) => { const t = clamp((x - a) / (b - a)); return t * t * (3 - 2 * t); };
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const normalize = v => { const l = Math.hypot(...v) || 1; return v.map(x => x / l); };

export function makeRandom(seed = 'Aster-04') {
  const text = String(seed);
  let state = 2166136261;
  for (let i = 0; i < text.length; i++) state = Math.imul(state ^ text.charCodeAt(i), 16777619);
  return () => {
    state = (state + 0x6d2b79f5) | 0;
    let x = Math.imul(state ^ state >>> 15, 1 | state);
    x ^= x + Math.imul(x ^ x >>> 7, 61 | x);
    return ((x ^ x >>> 14) >>> 0) / 4294967296;
  };
}

/** Positive opening means divergence; a normal points from A towards B. */
export function classifyBoundary(omegaA, omegaB, position, normalAtoB) {
  const r = normalize(position);
  const n0 = normalAtoB.map((v, i) => v - dot(normalAtoB, r) * r[i]);
  if (Math.hypot(...n0) < 1e-12) throw new RangeError('Boundary normal must have a nonzero tangent component');
  const n = normalize(n0);
  const velocity = cross(omegaB.map((v, i) => v - omegaA[i]), r);
  const opening = dot(velocity, n);
  const shear = dot(velocity, cross(r, n));
  const threshold = Math.max(0.00035, Math.abs(shear) * 0.38);
  return {
    type: Math.abs(opening) <= threshold ? 'transform' : opening < 0 ? 'convergent' : 'divergent',
    openingRadMyr: opening,
    shearRadMyr: shear,
    openingCmYear: opening * PLANET_RADIUS_KM * 0.1,
    shearCmYear: shear * PLANET_RADIUS_KM * 0.1,
  };
}

// Seeded 3-D simplex gradient noise: the direction domain closes the longitude
// seam and avoids a special pole/noise projection. No imported imagery is used.
function makeNoise(random) {
  const p = Uint8Array.from({ length: 256 }, (_, i) => i);
  for (let i = 255; i > 0; i--) { const j = Math.floor(random() * (i + 1)); [p[i], p[j]] = [p[j], p[i]]; }
  const perm = new Uint8Array(512);
  for (let i = 0; i < 512; i++) perm[i] = p[i & 255];
  const gx = [1,-1,1,-1,1,-1,1,-1,0,0,0,0];
  const gy = [1,1,-1,-1,0,0,0,0,1,-1,1,-1];
  const gz = [0,0,0,0,1,1,-1,-1,1,1,-1,-1];
  const corner = (x, y, z, h) => {
    let a = 0.6 - x*x - y*y - z*z;
    if (a < 0) return 0;
    a *= a;
    return a*a * (gx[h]*x + gy[h]*y + gz[h]*z);
  };
  return (x, y, z) => {
    const s = (x + y + z) / 3;
    const i = Math.floor(x+s), j = Math.floor(y+s), k = Math.floor(z+s);
    const t = (i+j+k) / 6;
    const a = x-i+t, b = y-j+t, c = z-k+t;
    let i1, j1, k1, i2, j2, k2;
    if (a >= b) {
      if (b >= c) { i1=1;j1=0;k1=0;i2=1;j2=1;k2=0; }
      else if (a >= c) { i1=1;j1=0;k1=0;i2=1;j2=0;k2=1; }
      else { i1=0;j1=0;k1=1;i2=1;j2=0;k2=1; }
    } else {
      if (b < c) { i1=0;j1=0;k1=1;i2=0;j2=1;k2=1; }
      else if (a < c) { i1=0;j1=1;k1=0;i2=0;j2=1;k2=1; }
      else { i1=0;j1=1;k1=0;i2=1;j2=1;k2=0; }
    }
    const ii=i&255, jj=j&255, kk=k&255;
    return 32 * (
      corner(a,b,c,perm[ii+perm[jj+perm[kk]]] % 12) +
      corner(a-i1+1/6,b-j1+1/6,c-k1+1/6,perm[ii+i1+perm[jj+j1+perm[kk+k1]]] % 12) +
      corner(a-i2+1/3,b-j2+1/3,c-k2+1/3,perm[ii+i2+perm[jj+j2+perm[kk+k2]]] % 12) +
      corner(a-0.5,b-0.5,c-0.5,perm[ii+1+perm[jj+1+perm[kk+1]]] % 12)
    );
  };
}

function makePlates(random, count) {
  const rotation = random() * TAU;
  return Array.from({ length: count }, (_, id) => {
    const y = clamp(1 - 2 * (id + 0.5 + (random()-0.5)*0.6) / count, -0.999, 0.999);
    const lon = rotation + id * 2.399963229728653 + (random()-0.5)*0.55;
    const c = Math.sqrt(1-y*y);
    const axisY = random()*2-1, axisLon=random()*TAU, axisC=Math.sqrt(1-axisY*axisY);
    const angularSpeed = (0.18 + random()*0.72) * PI/180;
    return {
      id, center:[c*Math.cos(lon), y, c*Math.sin(lon)],
      omega:[axisC*Math.cos(axisLon)*angularSpeed, axisY*angularSpeed, axisC*Math.sin(axisLon)*angularSpeed],
      initialAgeMyr: 35 + random()*125, continentalFraction:0, crust:'mixed',
    };
  });
}

// Fast chamfer distance on an equirectangular spherical metric, with wrapped
// east/west edges. Two forward/backward cycles handle periodic paths.
function propagateDistance(distance, width, height, cosLat) {
  const northSouth = PI * PLANET_RADIUS_KM / height;
  for (let cycle=0; cycle<2; cycle++) for (const sign of [1,-1]) {
    for (let yy=0; yy<height; yy++) {
      const y = sign > 0 ? yy : height-1-yy;
      const eastWest = TAU * PLANET_RADIUS_KM / width * Math.max(0.001, cosLat[y]);
      const diagonal = Math.hypot(eastWest, northSouth);
      for (let xx=0; xx<width; xx++) {
        const x = sign>0 ? xx : width-1-xx;
        const i = y*width+x;
        let best=distance[i];
        const horizontal = y*width+(x-sign+width)%width;
        if (distance[horizontal]+eastWest<best) best=distance[horizontal]+eastWest;
        const py=y-sign;
        if (py>=0 && py<height) {
          const vertical=py*width+x;
          if (distance[vertical]+northSouth<best) best=distance[vertical]+northSouth;
          const d1=py*width+(x+1)%width, d2=py*width+(x+width-1)%width;
          if (distance[d1]+diagonal<best) best=distance[d1]+diagonal;
          if (distance[d2]+diagonal<best) best=distance[d2]+diagonal;
        }
        distance[i]=best;
      }
    }
  }
}

export function generateWorld({ seed = 'Aster-04', width = 1024, height = 512, plateCount = 18 } = {}) {
  if (!Number.isInteger(width) || !Number.isInteger(height) || width<32 || height<16 || width>4096 || height>2048)
    throw new RangeError('World atlas dimensions must be integer width 32..4096 and height 16..2048');
  if (!Number.isInteger(plateCount) || plateCount<4 || plateCount>64)
    throw new RangeError('plateCount must be an integer from 4 to 64');
  const started = performance.now();
  const random = makeRandom(seed), noise = makeNoise(random);
  const plates = makePlates(random, plateCount);
  const size=width*height, data=new Float32Array(size*4), lights=new Uint8Array(size*4);
  const continent = new Float32Array(size), plateA=new Uint8Array(size), plateB=new Uint8Array(size);
  const boundaryDistance=new Float32Array(size), openingRate=new Float32Array(size), boundaryType=new Uint8Array(size);
  const warpedX=new Float32Array(size),warpedY=new Float32Array(size),warpedZ=new Float32Array(size);
  const coastDistance = new Float32Array(size), ridgeDistance=new Float32Array(size);
  coastDistance.fill(50000); ridgeDistance.fill(50000);
  const sinLat=new Float64Array(height), cosLat=new Float64Array(height), sinLon=new Float64Array(width), cosLon=new Float64Array(width);
  for(let y=0;y<height;y++) {const lat=((y+0.5)/height-0.5)*PI;sinLat[y]=Math.sin(lat);cosLat[y]=Math.cos(lat);}
  for(let x=0;x<width;x++) {const lon=((x+0.5)/width-0.5)*TAU;sinLon[x]=Math.sin(lon);cosLon[x]=Math.cos(lon);}
  const histogram=new Float64Array(2048);
  const offset=[random()*100,random()*100,random()*100];
  let areaWeight=0;
  for(let y=0;y<height;y++) for(let x=0;x<width;x++) {
    const i=y*width+x, rx=cosLat[y]*cosLon[x], ry=sinLat[y], rz=cosLat[y]*sinLon[x];
    // Ocean/continent outline is independent of the nearest-plate partition.
    const a=rx+offset[0],b=ry+offset[1],c=rz+offset[2];
    const f=0.65*noise(a*1.45,b*1.45,c*1.45)+0.28*noise(a*3.2,b*3.2,c*3.2)+
      0.13*noise(a*7.5,b*7.5,c*7.5)+0.06*noise(a*18,b*18,c*18)+0.025*noise(a*44,b*44,c*44);
    continent[i]=f;
    histogram[clamp(Math.floor((f+1.5)/3*2048),0,2047)]+=cosLat[y];
    areaWeight+=cosLat[y];
    // A small continuous domain deformation avoids ruler-straight plate edges.
    // Classification below uses this deformation's actual tangent gradient.
    warpedX[i]=rx+0.085*noise(a*2.3+71,b*2.3,c*2.3)+0.012*noise(a*7.1+19,b*7.1,c*7.1);
    warpedY[i]=ry+0.085*noise(a*2.3,b*2.3+37,c*2.3)+0.012*noise(a*7.1,b*7.1+47,c*7.1);
    warpedZ[i]=rz+0.085*noise(a*2.3,b*2.3,c*2.3+53)+0.012*noise(a*7.1,b*7.1,c*7.1+29);
  }
  for(let y=0;y<height;y++) for(let x=0;x<width;x++) {
    const i=y*width+x,rx=cosLat[y]*cosLon[x],ry=sinLat[y],rz=cosLat[y]*sinLon[x];
    const qx=warpedX[i],qy=warpedY[i],qz=warpedZ[i];
    let aID=0,bID=1,best=-2,second=-2;
    for(let p=0;p<plateCount;p++) {
      const pc=plates[p].center, d=qx*pc[0]+qy*pc[1]+qz*pc[2];
      if(d>best) {second=best;bID=aID;best=d;aID=p;} else if(d>second) {second=d;bID=p;}
    }
    plateA[i]=aID;plateB[i]=bID;
    const ca=plates[aID].center,cb=plates[bID].center;
    const dx=cb[0]-ca[0],dy=cb[1]-ca[1],dz=cb[2]-ca[2];
    const east=y*width+(x+1)%width,west=y*width+(x+width-1)%width;
    const north=Math.min(height-1,y+1)*width+x,south=Math.max(0,y-1)*width+x;
    const lonMetric=2*TAU/width*Math.max(0.001,cosLat[y]);
    const latMetric=(y===0||y===height-1?1:2)*PI/height;
    const ge=((warpedX[east]-warpedX[west])*dx+(warpedY[east]-warpedY[west])*dy+(warpedZ[east]-warpedZ[west])*dz)/lonMetric;
    const gn=((warpedX[north]-warpedX[south])*dx+(warpedY[north]-warpedY[south])*dy+(warpedZ[north]-warpedZ[south])*dz)/latMetric;
    let nx=-sinLon[x]*ge-sinLat[y]*cosLon[x]*gn,ny=cosLat[y]*gn,nz=cosLon[x]*ge-sinLat[y]*sinLon[x]*gn;
    const length=Math.max(1e-9,Math.hypot(nx,ny,nz));nx/=length;ny/=length;nz/=length;
    const oa=plates[aID].omega,ob=plates[bID].omega;
    const wx=ob[0]-oa[0],wy=ob[1]-oa[1],wz=ob[2]-oa[2];
    const vx=wy*rz-wz*ry,vy=wz*rx-wx*rz,vz=wx*ry-wy*rx;
    const opening=vx*nx+vy*ny+vz*nz;
    const shear=vx*(ry*nz-rz*ny)+vy*(rz*nx-rx*nz)+vz*(rx*ny-ry*nx);
    const type=Math.abs(opening)<=Math.max(0.00035,Math.abs(shear)*0.38)?3:opening<0?1:2;
    boundaryDistance[i]=Math.min(12000,(best-second)/Math.max(0.05,length)*PLANET_RADIUS_KM);
    openingRate[i]=opening*PLANET_RADIUS_KM;
    boundaryType[i]=type;
  }
  let cumulative=0, threshold=0;
  for(let i=0;i<histogram.length;i++) { cumulative+=histogram[i];if(cumulative>=areaWeight*0.665){threshold=(i+0.5)/2048*3-1.5;break;} }
  const plateArea=new Float64Array(plateCount),plateLand=new Float64Array(plateCount);
  let totalHalfRate=0,ridgeWeight=0;
  for(let y=0;y<height;y++) for(let x=0;x<width;x++) {
    const i=y*width+x,land=continent[i]>=threshold;
    plateArea[plateA[i]]+=cosLat[y];if(land)plateLand[plateA[i]]+=cosLat[y];
    const east=y*width+(x+1)%width,north=Math.min(height-1,y+1)*width+x;
    if(land!==(continent[east]>=threshold) || land!==(continent[north]>=threshold)) {
      coastDistance[i]=0;coastDistance[east]=0;coastDistance[north]=0;
    }
    if(!land && boundaryType[i]===2 && boundaryDistance[i]<Math.max(25,PI*PLANET_RADIUS_KM/height*0.8)) {
      ridgeDistance[i]=boundaryDistance[i];
      totalHalfRate+=Math.max(5,openingRate[i]*0.5)*cosLat[y];ridgeWeight+=cosLat[y];
    }
  }
  for(const plate of plates) {
    plate.continentalFraction=plateLand[plate.id]/plateArea[plate.id];
    plate.crust=plate.continentalFraction>0.6?'continental':plate.continentalFraction<0.22?'oceanic':'mixed';
  }
  propagateDistance(coastDistance,width,height,cosLat);
  propagateDistance(ridgeDistance,width,height,cosLat);
  // A single generated mean half-spreading rate makes age continuous where the
  // influence of separate ridge segments meets. It is a cooling-age proxy.
  const meanHalfSpreadingRate=totalHalfRate/Math.max(1,ridgeWeight)||30;
  const boundaryArea={convergent:0,divergent:0,transform:0};
  let weightedLand=0,minElevation=Infinity,maxElevation=-Infinity,weightedDepth=0,weightedOcean=0,weightedHeight=0,weightedAge=0;
  let landingScore=-Infinity,landing={lat:0,lon:0};
  for(let y=0;y<height;y++) for(let x=0;x<width;x++) {
    const i=y*width+x,j=i*4,rx=cosLat[y]*cosLon[x],ry=sinLat[y],rz=cosLat[y]*sinLon[x];
    const f=continent[i]-threshold,land=f>=0,d=boundaryDistance[i],type=boundaryType[i];
    const a=rx+offset[0],b=ry+offset[1],c=rz+offset[2];
    const n1=noise(a*24,b*24,c*24),n2=noise(a*62,b*62,c*62),n3=noise(a*155,b*155,c*155);
    const ridged=Math.pow(1-Math.abs(n1*0.65+n2*0.25+n3*0.1),3);
    const detail=n1*0.16+n2*0.075+n3*0.035;
    const distance=coastDistance[i],rate=clamp(Math.abs(openingRate[i])/80,0,1.6);
    const age=clamp(ridgeDistance[i]/meanHalfSpreadingRate,0,180);
    let elevation;
    if(land) {
      const edge=smooth(0,0.018,f);
      const interior=0.10+0.72*smooth(0,850,distance)+Math.max(0,f)*0.95;
      elevation=edge*(interior+detail*0.75);
      if(openingRate[i]<0) {
        // Broad collision uplift and sharper fold belts share the same boundary.
        const belt=Math.exp(-Math.pow((d-45)/180,2));
        const plateau=Math.exp(-Math.pow(d/420,2));
        elevation+=edge*rate*(belt*(1.45+4.2*ridged)+plateau*0.6);
      } else if(openingRate[i]>0) {
        elevation+=edge*(0.75*Math.exp(-Math.pow((d-100)/90,2))-0.8*Math.exp(-Math.pow(d/38,2)))*rate;
      }
      if(type===3)elevation+=edge*0.10*Math.exp(-Math.pow(d/65,2))*(0.25+ridged);
    } else {
      // Half-space cooling is useful for young crust; old seafloor approaches a
      // plate-cooling asymptote rather than subsiding without bound.
      const coolingDepth=age<=70?2.6+0.33*Math.sqrt(age):6.3-(6.3-2.6-0.33*Math.sqrt(70))*Math.exp(-(age-70)/62.8);
      const deep=-coolingDepth+detail*0.45;
      const shelf=-0.015-0.19*smooth(0,75,distance);
      elevation=shelf+(deep-shelf)*smooth(55,230,distance);
      if(openingRate[i]<0) {
        const A=plates[plateA[i]],B=plates[plateB[i]];
        const overriding=A.continentalFraction>B.continentalFraction+0.25 ||
          (Math.abs(A.continentalFraction-B.continentalFraction)<=0.25 && A.initialAgeMyr<B.initialAgeMyr);
        const trench=Math.exp(-Math.pow(d/55,2));
        elevation-=3.5*rate*trench*smooth(15,100,distance);
        if(overriding) {
          // Arc sits ~140 km behind trench on overriding lithosphere.
          const arc=Math.exp(-Math.pow((d-145)/65,2));
          elevation+=rate*arc*(3.5+3.8*ridged)*smooth(30,130,distance);
        }
      }
      if(openingRate[i]>0) elevation-=0.18*rate*Math.exp(-Math.pow(d/20,2));
    }
    elevation=clamp(elevation,-10.95,8.85);
    const latitude=((y+0.5)/height-0.5)*PI;
    const temperature=29-53*Math.pow(Math.abs(sinLat[y]),1.45)-6.5*Math.max(0,elevation)+noise(a*3.1,b*3.1,c*3.1)*2.5;
    data[j]=elevation;data[j+2]=temperature;data[j+3]=plateA[i]+(d<150?type/10:0);
    if(d<150)boundaryArea[['','convergent','divergent','transform'][type]]+=cosLat[y];
    const weight=cosLat[y];
    minElevation=Math.min(minElevation,elevation);maxElevation=Math.max(maxElevation,elevation);
    if(elevation>=0) {weightedLand+=weight;weightedHeight+=weight*elevation;}
    else {weightedOcean+=weight;weightedDepth-=weight*elevation;weightedAge+=weight*age;}
    // A temperate coastal ridge, clear of the pole and near both relief and water.
    if(elevation>0.1 && elevation<2.8 && Math.abs(latitude)<1.0 && distance<380) {
      const score=3*Math.exp(-Math.pow((elevation-0.65)/0.8,2))+2*Math.exp(-distance/160)+
        (type===1?2*Math.exp(-Math.pow((d-250)/200,2)):0)-Math.abs(latitude-0.4)*0.3;
      if(score>landingScore) {landingScore=score;landing={lat:latitude,lon:((x+0.5)/width-0.5)*TAU};}
    }
  }
  // Climatological moisture: latitude cells + ocean fetch + an upwind barrier
  // approximation. Six upstream samples are resolution-independent angles.
  for(let y=0;y<height;y++) for(let x=0;x<width;x++) {
    const i=y*width+x,j=i*4,lat=Math.abs(((y+0.5)/height-0.5)*PI);
    const elevation=data[j],wind=lat>PI/6&&lat<PI/3?1:-1;
    let barrier=0,oceanFetch=0;
    for(let step=1;step<=6;step++) {
      const shift=Math.round(step*width/180/Math.max(0.2,cosLat[y]));
      const xx=((x-wind*shift)%width+width)%width;
      const upstream=data[(y*width+xx)*4];
      barrier=Math.max(barrier,(upstream-elevation)*Math.exp(-step*0.15));
      if(upstream<0)oceanFetch=Math.max(oceanFetch,Math.exp(-step*0.22));
    }
    const rx=cosLat[y]*cosLon[x]+offset[0],ry=sinLat[y]+offset[1],rz=cosLat[y]*sinLon[x]+offset[2];
    const equatorial=0.42*Math.exp(-Math.pow(lat/0.27,2));
    const subtropical=0.33*Math.exp(-Math.pow((lat-0.5)/0.2,2));
    const temperate=0.19*Math.exp(-Math.pow((lat-0.95)/0.3,2));
    data[j+1]=elevation<0?1:clamp(0.36+equatorial-subtropical+temperate+oceanFetch*0.17+
      noise(rx*4,ry*4,rz*4)*0.17-Math.min(0.65,barrier*0.2)+0.1*Math.exp(-coastDistance[i]/300),0.025,0.99);
  }
  const settlements=makeSettlements({random,noise,offset,data,lights,width,height,coastDistance,cosLat});
  let litPixels=0,litLandArea=0;
  for(let y=0;y<height;y++)for(let x=0;x<width;x++)if(lights[(y*width+x)*4+3]>0){litPixels++;litLandArea+=cosLat[y];}
  const totalBoundary=boundaryArea.convergent+boundaryArea.divergent+boundaryArea.transform || 1;
  const stats={
    seed:String(seed),plateCount,width,height,landFraction:weightedLand/areaWeight,oceanFraction:weightedOcean/areaWeight,
    minElevationKm:minElevation,maxElevationKm:maxElevation,meanLandElevationKm:weightedHeight/Math.max(weightedLand,1),
    meanOceanDepthKm:weightedDepth/Math.max(weightedOcean,1),meanOceanAgeMyr:weightedAge/Math.max(weightedOcean,1),
    meanHalfSpreadingKmMyr:meanHalfSpreadingRate,
    boundaryFractions:Object.fromEntries(Object.entries(boundaryArea).map(([k,v])=>[k,v/totalBoundary])),
    settlementCount:settlements.cities.length,corridorCount:settlements.corridorCount,litPixels,litLandFraction:litLandArea/Math.max(weightedLand,1),
    atlasMiB:(data.byteLength+lights.byteLength)/1048576,generationMs:performance.now()-started,
    resolutionKm:TAU*PLANET_RADIUS_KM/width,model:'kinematic plates + reduced climate; no geodynamic integration',
  };
  return {width,height,data,lights,stats,plates,landing};
}

function makeSettlements({random,noise,offset,data,lights,width,height,coastDistance,cosLat}) {
  const cities=[];
  const suitability=i=>{
    const h=data[i*4],t=data[i*4+2],m=data[i*4+1];
    if(h<=0.025||h>1.9||t<-1||t>32||m<0.14)return 0;
    return Math.exp(-h/0.65)*smooth(-1,10,t)*(1-smooth(27,34,t))*
      (0.25+0.75*Math.exp(-coastDistance[i]/240))*(0.4+0.6*smooth(0.12,0.45,m));
  };
  const target=105;
  for(let attempt=0;attempt<25000 && cities.length<target;attempt++) {
    const lat=Math.asin(random()*2-1),lon=random()*TAU-PI;
    const x=Math.floor((lon/TAU+0.5)*width)%width,y=clamp(Math.floor((lat/PI+0.5)*height),0,height-1),i=y*width+x;
    const r=[Math.cos(lat)*Math.cos(lon),Math.sin(lat),Math.cos(lat)*Math.sin(lon)];
    const regional=smooth(-0.4,0.4,noise(r[0]*2.2+offset[1],r[1]*2.2+offset[2],r[2]*2.2+offset[0]));
    if(random()>suitability(i)*(0.06+0.94*regional*regional))continue;
    if(cities.some(city=>(city.x===x&&city.y===y)||dot(city.r,r)>0.99975))continue;
    cities.push({x,y,r,power:0.4+random()*0.6,radiusKm:30+random()*70});
  }
  const stamp=(cx,cy,radiusKm,power)=>{
    const stepKm=PI*PLANET_RADIUS_KM/height;
    const ry=Math.max(0.6,radiusKm/stepKm),rx=ry*width/(height*2)/Math.max(0.12,cosLat[clamp(Math.round(cy),0,height-1)]);
    for(let oy=-Math.ceil(ry*2.5);oy<=Math.ceil(ry*2.5);oy++) {
      const y=Math.round(cy+oy);if(y<0||y>=height)continue;
      for(let ox=-Math.ceil(rx*2.5);ox<=Math.ceil(rx*2.5);ox++) {
        const x=((Math.round(cx+ox)%width)+width)%width,i=y*width+x,j=i*4;
        if(data[j]<=0.025||data[j]>1.95||data[j+2]<-3)continue;
        const radial=(ox/rx)**2+(oy/ry)**2;
        if(radial>6.25)continue;
        // Ragged urban fringes and darker gaps preserve distinct metro clusters.
        const texture=0.3+0.7*random();
        const intensity=Math.round(255*power*Math.exp(-radial*1.45)*texture*Math.exp(-data[j]/2));
        if(intensity<3)continue;
        const alpha=Math.max(lights[j+3],intensity);
        lights[j]=alpha;lights[j+1]=Math.round(alpha*0.74);lights[j+2]=Math.round(alpha*0.41);lights[j+3]=alpha;
      }
    }
  };
  for(const city of cities) {
    stamp(city.x,city.y,city.radiusKm,city.power);
    for(let s=0;s<6;s++) {
      const angle=random()*TAU,range=(50+random()*180)/(PI*PLANET_RADIUS_KM/height);
      stamp(city.x+Math.cos(angle)*range*width/(height*2)/Math.max(0.2,cosLat[city.y]),city.y+Math.sin(angle)*range,18+random()*30,city.power*(0.15+random()*0.25));
    }
  }
  let corridorCount=0;
  const connected=new Set();
  for(let i=0;i<cities.length;i++) {
    const a=cities[i];
    const nearest=cities.map((b,j)=>({j,d:j===i?-1:dot(a.r,b.r)})).filter(n=>n.d>0.985).sort((a,b)=>b.d-a.d).slice(0,2);
    for(const neighbor of nearest) {
      const b=cities[neighbor.j],key=[Math.min(i,neighbor.j),Math.max(i,neighbor.j)].join(':');
      if(connected.has(key))continue;connected.add(key);
      let dx=b.x-a.x;if(dx>width/2)dx-=width;if(dx<-width/2)dx+=width;
      const dy=b.y-a.y,steps=Math.max(1,Math.ceil(Math.hypot(dx*Math.max(0.2,cosLat[a.y]),dy)*2));
      let blocked=false;
      for(let s=0;s<=steps;s++) {
        const x=((Math.round(a.x+dx*s/steps)%width)+width)%width,y=clamp(Math.round(a.y+dy*s/steps),0,height-1);
        const elevation=data[(y*width+x)*4];if(elevation<=0.025||elevation>1.8){blocked=true;break;}
      }
      if(blocked)continue;
      corridorCount++;
      for(let s=0;s<=steps;s++) {
        if(random()<0.36)continue;
        stamp(a.x+dx*s/steps,a.y+dy*s/steps,8+random()*10,0.045+random()*0.055);
      }
    }
  }
  return {cities,corridorCount};
}

/** Bilinear physical channels, categorical nearest plate, periodic longitude. */
export function sampleWorld(world, lat, lon) {
  if(!Number.isFinite(lat)||!Number.isFinite(lon))throw new RangeError('Latitude and longitude must be finite radians');
  const {width,height,data,lights}=world;
  const u=((lon/TAU+0.5)%1+1)%1*width-0.5;
  const v=clamp(lat/PI+0.5)*height-0.5;
  const x0=((Math.floor(u)%width)+width)%width,x1=(x0+1)%width;
  const y0=clamp(Math.floor(v),0,height-1),y1=clamp(Math.floor(v)+1,0,height-1);
  const fx=u-Math.floor(u),fy=clamp(v-Math.floor(v));
  const indices=[(y0*width+x0)*4,(y0*width+x1)*4,(y1*width+x0)*4,(y1*width+x1)*4];
  const weights=[(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy];
  const channel=(array,c)=>indices.reduce((sum,index,k)=>sum+array[index+c]*weights[k],0);
  const nx=((Math.round(u)%width)+width)%width,ny=clamp(Math.round(v),0,height-1),packed=data[(ny*width+nx)*4+3];
  const elevation=channel(data,0),plate=Math.floor(packed+0.001),classID=Math.round((packed-plate)*10);
  return {
    elevation,elevationKm:elevation,depthKm:Math.max(0,-elevation),moisture:channel(data,1),temperature:channel(data,2),
    plate,boundaryClass:['interior','convergent','divergent','transform'][classID]??'interior',
    lightIntensity:elevation<=0?0:channel(lights,3)/255,
    lightRGB:elevation<=0?[0,0,0]:[channel(lights,0)/255,channel(lights,1)/255,channel(lights,2)/255],
  };
}
