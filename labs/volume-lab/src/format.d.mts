export const LOG_K: number;
export function encodeByte(v: number, max: number): number;
export function decodeByte(b: number, max: number): number;
export function toPlanes(d: Uint8Array, channels: number, nx: number): Uint8Array;
export function fromPlanes(d: Uint8Array, channels: number, nx: number): Uint8Array;
export function pack(header: object, main: Uint8Array, light: Uint8Array, deflate: (b: Uint8Array) => Uint8Array): Uint8Array;
export function unpack(bytes: Uint8Array, inflate: (b: Uint8Array) => Uint8Array | Promise<Uint8Array>): Promise<{ header: unknown; main: Uint8Array; light: Uint8Array }>;
