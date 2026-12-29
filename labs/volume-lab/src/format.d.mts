export interface Channel { name: string; role: string; code: 'log' | 'linear'; min?: number; max: number }
export interface GridInfo { name: string; size: [number, number, number]; channels: Channel[]; wrap?: 'clamp' | 'repeat' | 'mirror' }
export interface Grid extends GridInfo { data: Uint8Array }
export interface FileHeader { version: number; id: string; name: string; kind: string; note: string; credit: string | null; half: [number, number, number]; sizePc?: number; renderer: string; settings: unknown }
export const LOG_K: number;
export const VERSION: number;
export function encodeByte(v: number, max: number): number;
export function decodeByte(b: number, max: number): number;
export function decodeChannel(b: number, c: Pick<Channel, 'code' | 'min' | 'max'>): number;
export function toPlanes(d: Uint8Array, channels: number, nx: number): Uint8Array;
export function fromPlanes(d: Uint8Array, channels: number, nx: number): Uint8Array;
export function pack(header: object, grids: Grid[], deflate: (b: Uint8Array) => Uint8Array): Uint8Array;
export function unpack(bytes: Uint8Array, inflate: (b: Uint8Array) => Uint8Array | Promise<Uint8Array>): Promise<{ header: FileHeader; grids: Grid[] }>;
export function findRole(grids: Grid[], role: string): { grid: Grid; at: number[] } | null;
