// ia - the Internet Archive: item metadata, and files through its CORS
// endpoint. Everything is cached by store.js.

import { cachedBytes, cachedJSON } from './store.js';

const path = (p) => p.split('/').map(encodeURIComponent).join('/');

/** "Thunder (1990 12 01)(Forces of Evil)" -> "Thunder". */
export const displayTitle = (t) => t.replace(/\s*[([].*$/, '').replace(/\s+/g, ' ').trim() || t;

/** Item metadata (files, CSDb fields), cached for a month. */
export const metadata = (id) => cachedJSON(`https://archive.org/metadata/${encodeURIComponent(id)}`, 30 * 24 * 3600e3);

/** One file of an item, cached for good. */
export const download = (id, name, onProgress) => cachedBytes(`https://archive.org/cors/${encodeURIComponent(id)}/${path(name)}`, { onProgress });

export const thumb = (id) => `https://archive.org/services/img/${encodeURIComponent(id)}`;
export const fileUrl = (id, name) => `https://archive.org/download/${encodeURIComponent(id)}/${path(name)}`;
