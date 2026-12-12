export function createNoise(seed=1847,size=64){
  let s=seed>>>0;const data=new Uint8Array(size**3);
  for(let i=0;i<data.length;i++){s^=s<<13;s^=s>>>17;s^=s<<5;data[i]=(s>>>0)&255;}
  return {size,data};
}
export function sampleNoise(volume,x,y,z){
  const {size:s,data}=volume;const a=[x-.5,y-.5,z-.5],v=a.map(Math.floor),f=a.map((n,i)=>{const t=n-v[i];return t*t*(3-2*t);});
  let result=0;
  for(let k=0;k<2;k++)for(let j=0;j<2;j++)for(let i=0;i<2;i++){
    const ix=((v[0]+i)%s+s)%s,iy=((v[1]+j)%s+s)%s,iz=((v[2]+k)%s+s)%s;
    result+=data[(iz*s+iy)*s+ix]/255*(i?f[0]:1-f[0])*(j?f[1]:1-f[1])*(k?f[2]:1-f[2]);
  }return result;
}
export const smooth=(a,b,x)=>{const t=Math.max(0,Math.min(1,(x-a)/(b-a)));return t*t*(3-2*t);};
export function detailHeight(volume,n,h,sea=0){
  const p=n.map(x=>x*6371);const oct=(f)=>sampleNoise(volume,...p.map(x=>x*f))-.5;
  return smooth(.02,.5,h-sea)*((.12+Math.min(Math.max(h,0),5)*.16)*(oct(.13)*1.1+oct(.53)*.3)+oct(2.1)*.012+oct(15)*.0012);
}
