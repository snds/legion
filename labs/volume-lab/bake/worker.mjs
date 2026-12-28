// One worker: fills whole z-slices of shared grids. Three passes, driven by bake.mjs.
import { workerData, parentPort } from 'node:worker_threads';
import { loadRecipe } from './recipes/index.mjs';
import { fillFields, traceLight, coarseLight } from './passes.mjs';

const { id, grid, lightGrid, buffers } = workerData;
const recipe = await loadRecipe(id);
const g = Object.fromEntries(Object.entries(buffers).map(([k, b]) => [k, new Float32Array(b)]));
const passes = { fillFields, traceLight, coarseLight };

parentPort.on('message', ({ pass, z, arg }) => {
  passes[pass]({ recipe, grid, lightGrid, g, z, arg });
  parentPort.postMessage({ z });
});
