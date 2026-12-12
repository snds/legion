import test from 'node:test';
import assert from 'node:assert/strict';
import { generateWorld, sampleWorld, makeRandom, classifyBoundary } from '../src/world.js';

test('Euler velocity produces analytical convergence, divergence and transform signs', () => {
  // At +X, +Z angular velocity moves a plate towards +Y. A is the -Y side.
  const r=[1,0,0],normal=[0,1,0];
  assert.equal(classifyBoundary([0,0,0.01],[0,0,-0.01],r,normal).type,'convergent');
  assert.equal(classifyBoundary([0,0,-0.01],[0,0,0.01],r,normal).type,'divergent');
  assert.equal(classifyBoundary([0,0.01,0],[0,-0.01,0],r,normal).type,'transform');
  assert.ok(classifyBoundary([0,0,-0.01],[0,0,0.01],r,normal).openingCmYear>0);
  assert.equal(classifyBoundary([0,0,0.01],[0,0,-0.01],r.map(x=>x*4),normal).type,'convergent');
  assert.throws(()=>classifyBoundary([0,0,0],[0,1,0],r,[1,0,0]),RangeError);
});

test('seed determinism includes elevations, climate, lights and plate motions', () => {
  const a=generateWorld({seed:'repeat',width:128,height:64});
  const b=generateWorld({seed:'repeat',width:128,height:64});
  const c=generateWorld({seed:'different',width:128,height:64});
  assert.deepEqual(a.data,b.data);assert.deepEqual(a.lights,b.lights);assert.deepEqual(a.plates,b.plates);
  assert.notDeepEqual(a.data,c.data);assert.deepEqual(a.landing,b.landing);
  const ra=makeRandom(17),rb=makeRandom(17);
  for(let i=0;i<20;i++)assert.equal(ra(),rb());
});

test('seeded worlds have finite physical channels, mixed crust and lights only on lowland', () => {
  for(const seed of ['Aster-04','Oceanus',42]) {
    const w=generateWorld({seed,width:256,height:128});
    let ocean=0,land=0,lights=0,mountains=0;
    for(let i=0;i<w.data.length;i+=4) {
      const [h,m,t,p]=w.data.subarray(i,i+4);
      assert.ok(Number.isFinite(h)&&h>=-10.95-1e-5&&h<=8.85+1e-5);
      assert.ok(Number.isFinite(m)&&m>=0&&m<=1);
      assert.ok(Number.isFinite(t)&&t>-100&&t<40);
      assert.ok(Number.isFinite(p)&&p>=0&&p<18);
      if(h>=0)land++;else ocean++;
      if(h>3)mountains++;
      if(w.lights[i+3]>0) {lights++;assert.ok(h>0.025&&h<=1.95);assert.ok(t>=-3);}
      if(h<=0)assert.equal(w.lights[i]+w.lights[i+1]+w.lights[i+2]+w.lights[i+3],0);
    }
    assert.ok(land>0&&ocean>0&&mountains>0&&lights>0);
    assert.ok(w.stats.oceanFraction>0.55&&w.stats.oceanFraction<0.8);
    assert.ok(w.stats.meanOceanDepthKm>2&&w.stats.meanOceanDepthKm<7);
    assert.ok(w.stats.litLandFraction>0&&w.stats.litLandFraction<0.2);
    assert.ok(sampleWorld(w,w.landing.lat,w.landing.lon).elevation>0);
    assert.ok(w.plates.some(p=>p.continentalFraction>0.3));
  }
});

test('longitude wrapping and pixel centre sampling preserve the atlas coordinate contract', () => {
  const world=generateWorld({seed:23,width:128,height:64});
  for(const lon of [-Math.PI,-2.1,0,Math.PI,4*Math.PI+0.25]) {
    const a=sampleWorld(world,0.3,lon),b=sampleWorld(world,0.3,lon+2*Math.PI);
    assert.ok(Math.abs(a.elevation-b.elevation)<1e-9);
    assert.ok(Math.abs(a.moisture-b.moisture)<1e-9);
  }
  const x=47,y=22,i=(y*world.width+x)*4;
  const p=sampleWorld(world,((y+0.5)/world.height-0.5)*Math.PI,((x+0.5)/world.width-0.5)*Math.PI*2);
  assert.ok(Math.abs(p.elevation-world.data[i])<1e-9);
  assert.equal(p.depthKm,Math.max(0,-p.elevation));
  for(const lat of [-Math.PI/2,Math.PI/2])assert.ok(Number.isFinite(sampleWorld(world,lat,0).elevation));
  assert.throws(()=>sampleWorld(world,NaN,0),RangeError);
});

test('invalid atlas or plate dimensions fail before generation', () => {
  assert.throws(()=>generateWorld({width:0}),RangeError);
  assert.throws(()=>generateWorld({height:2.5}),RangeError);
  assert.throws(()=>generateWorld({plateCount:1}),RangeError);
});
