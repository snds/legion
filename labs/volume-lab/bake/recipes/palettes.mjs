// Colors for the three emitters, linear light. Natural = close to what each spectral line looks like.
// Hubble = the usual narrowband mapping: sulfur red, hydrogen green, oxygen blue, softened the way
// published images are.
export const LINES = ['Hydrogen (H-alpha)', 'Oxygen (O III)', 'Sulfur (S II)'];
export const LINE_PALETTES = {
  natural: [[1.0, 0.16, 0.2], [0.1, 0.85, 0.72], [0.95, 0.06, 0.05]],
  hubble: [[0.62, 0.5, 0.13], [0.06, 0.42, 0.95], [1.0, 0.3, 0.08]],
};
