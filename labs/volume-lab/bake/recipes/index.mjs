// The list of objects. To add one: write a recipe file, add one line here, bake.
const RECIPES = {
  pillars: () => import('./pillars.mjs'),
  'planetary-nebula': () => import('./planetary-nebula.mjs'),
  'supernova-remnant': () => import('./supernova-remnant.mjs'),
  'reflection-nebula': () => import('./reflection-nebula.mjs'),
  'planet-forming-disk': () => import('./planet-forming-disk.mjs'),
};
export const RECIPE_IDS = Object.keys(RECIPES);

const REQUIRED = ['name', 'kind', 'note', 'half', 'sizePc', 'emitters', 'palettes', 'look', 'lights', 'sample'];
export async function loadRecipe(id) {
  if (!Object.hasOwn(RECIPES, id)) throw new Error(`Unknown object "${id}". Known: ${RECIPE_IDS.join(', ')}`);
  const r = (await RECIPES[id]()).default;
  const missing = REQUIRED.filter((k) => r[k] === undefined);
  if (missing.length) throw new Error(`Recipe "${id}" is missing: ${missing.join(', ')}`);
  if (Math.abs(Math.max(...r.half) - 1) > 1e-6) throw new Error(`Recipe "${id}": the longest half-size must be 1`);
  return r;
}
