import { STARTING_SKIN } from '../character/character.rules';

/// Outfits on sale, by the game's skin number.
export const OUTFITS: { skin: number; name: string; price: number }[] = [
  { skin: STARTING_SKIN, name: 'Mochilero', price: 60 },
  { skin: 23, name: 'Skater', price: 80 },
  { skin: 29, name: 'Sudadera', price: 90 },
  { skin: 7, name: 'Vaqueros', price: 90 },
  { skin: 60, name: 'Casual', price: 100 },
  { skin: 170, name: 'Camiseta', price: 100 },
  { skin: 188, name: 'Verano', price: 120 },
  { skin: 98, name: 'Camisa', price: 150 },
  { skin: 12, name: 'Elegante', price: 250 },
  { skin: 40, name: 'Vestido', price: 180 },
  { skin: 55, name: 'Ejecutiva', price: 280 },
  { skin: 93, name: 'Urbana', price: 140 },
  { skin: 150, name: 'Oficina', price: 260 },
  { skin: 192, name: 'Deportiva', price: 110 },
  { skin: 46, name: 'Traje claro', price: 350 },
  { skin: 17, name: 'Traje', price: 400 },
];

export const CLOTHES_SHOP = 'Tienda de ropa';
export const OUTFIT_PREFIX = 'skin:';

export const outfitOf = (key: string) => OUTFITS.find((o) => `${OUTFIT_PREFIX}${o.skin}` === key);
