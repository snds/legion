import test from 'node:test';
import assert from 'node:assert/strict';
import {PlanetCamera,basis,dot,length} from '../src/camera.js';
import {createNoise,detailHeight,sampleNoise} from '../src/noise.js';
import {Weather} from '../src/weather.js';
import {generateWorld} from '../src/world.js';

test('camera stays above the same spherical terrain throughout orbit-to-ground insertion',()=>{
  const camera=new PlanetCamera(()=>1.25);camera.startDescent(0);
  let previous=Infinity;
  for(let i=0;i<=2500;i++){
    camera.update(i/100);const clearance=camera.altitude-1.25;
    assert.ok(clearance>=.001999);assert.ok(clearance<=previous+1e-7);previous=clearance;
    const b=camera.vectors();assert.ok(Math.abs(length(b.position)-(6371+camera.altitude))<1e-8);
    assert.ok(Math.abs(dot(b.forward,b.right))<1e-12);
  }
  assert.ok(Math.abs(previous-.008)<1e-8);assert.equal(camera.pose,'surface');
});
test('camera axes stay orthonormal near poles and looking above/below horizon',()=>{
  for(const lat of [-Math.PI/2+.0001,-.4,0,.7,Math.PI/2-.0001])for(const pitch of [-1.3,0,.8,1.56]){
    const {forward,right,up}=basis(lat,2.9,pitch,2.3);
    for(const v of [forward,right,up])assert.ok(Math.abs(length(v)-1)<1e-10);
    for(const [a,b]of [[forward,right],[right,up],[forward,up]])assert.ok(Math.abs(dot(a,b))<1e-10);
  }
});
test('volume repeat sampling closes its domain and terrain detail vanishes below the ocean',()=>{
  const noise=createNoise();assert.ok(Math.abs(sampleNoise(noise,2.3,1.2,-5)-sampleNoise(noise,66.3,65.2,59))<1e-12);
  assert.equal(detailHeight(noise,[1,0,0],-5),0);
  assert.ok(Number.isFinite(detailHeight(noise,[1,0,0],6)));
});
test('fixed-step weather is reproducible, bounded, evolves, and rejects unstable timesteps',()=>{
  const world=generateWorld({seed:1847,width:128,height:64,plateCount:12});const noise=createNoise();
  const a=new Weather(world,noise,64,32),b=new Weather(world,noise,64,32);const original=a.data.slice();
  for(let i=0;i<30;i++){a.step(.2);b.step(.2);}
  assert.deepEqual(a.data,b.data);assert.notDeepEqual(a.data,original);
  for(const h of a.humidity)assert.ok(Number.isFinite(h)&&h>=0&&h<=1);
  assert.throws(()=>a.step(3),/timestep/);assert.equal(a.steps,30);
});
