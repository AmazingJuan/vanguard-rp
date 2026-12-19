/// Interiors of the game that a door can lead to: where one appears when entering.
export const INTERIORS: Record<string, { interior: number; x: number; y: number; z: number; angle: number }> = {
  'Casa de CJ': { interior: 3, x: 2496.05, y: -1692.09, z: 1014.74, angle: 180 },
  'Casa de Ryder': { interior: 2, x: 2468.84, y: -1698.35, z: 1013.51, angle: 90 },
  'Casa de Sweet': { interior: 1, x: 2525.04, y: -1679.11, z: 1015.5, angle: 270 },
  'Tienda 24/7': { interior: 17, x: -25.88, y: -185.87, z: 1003.55, angle: 0 },
  'Tienda de armas': { interior: 1, x: 286.15, y: -40.64, z: 1001.57, angle: 0 },
  'Tienda de ropa': { interior: 15, x: 207.74, y: -111.26, z: 1005.13, angle: 0 },
  'Pizzería': { interior: 5, x: 372.35, y: -133.32, z: 1001.49, angle: 0 },
  Hamburguesería: { interior: 10, x: 362.84, y: -75.08, z: 1001.51, angle: 315 },
  Bar: { interior: 11, x: 502.33, y: -67.75, z: 998.76, angle: 180 },
  Gimnasio: { interior: 5, x: 772.11, y: -3.9, z: 1000.73, angle: 0 },
  Oficinas: { interior: 3, x: 384.81, y: 173.8, z: 1008.38, angle: 90 },
  'Comisaría': { interior: 6, x: 246.78, y: 62.23, z: 1003.64, angle: 0 },
};
