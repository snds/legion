/** Select a repeatable valley overlook facing nearby high relief in the real atlas. */
export function chooseLanding(world){
  const {width:w,height:h,data}=world;let best=null;
  for(let y=Math.floor(h*.18);y<Math.floor(h*.82);y+=2)for(let x=0;x<w;x+=2){
    const elevation=data[(y*w+x)*4],temp=data[(y*w+x)*4+2];if(elevation<2.3||elevation>5.0||temp<-15)continue;
    for(const [dx,dy]of [[1,0],[-1,0],[0,1],[0,-1]]){
      const xx=(x+dx+w)%w,yy=y+dy,peak=data[(yy*w+xx)*4];
      const score=elevation-peak-.05*Math.abs(y/h-.5);
      if(peak<1.0&&(!best||score>best.score))best={x,y,dx,dy,score};
    }
  }
  if(!best)return world.landing;
  const lat=((best.y+.5)/h-.5)*Math.PI,lon=((best.x+.5)/w-.5)*Math.PI*2;
  return {lat,lon,yaw:Math.atan2(best.dx*Math.cos(lat),best.dy),description:'Tectonic highland overlook'};
}
