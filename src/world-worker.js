import { generateWorld } from './world.js';

self.onmessage = ({ data }) => {
  const options = data?.options ?? data ?? {};
  try {
    const world = generateWorld(options);
    self.postMessage({ type:'world', world, requestId:data?.requestId }, [world.data.buffer, world.lights.buffer]);
  } catch (error) {
    self.postMessage({ type:'error', message:error instanceof Error ? error.message : String(error), requestId:data?.requestId });
  }
};
