// The README / ficsit.app banner and the 1024px logo (docs/media), from scripts/make-media.py's renders.
// Run: node scripts/make-banner.mjs   (see brand.mjs for what it needs)
import {banner, draw, logo} from './brand.mjs';
const [panel, box] = ['panel', 'switch'].map(n => `docs/media/render-${n}.png`);
await draw({
  'banner.png': banner({name: 'Hypertweaks', tagline: 'Optional quality of life settings for your game', floor: '#B4BCE6', ink: '#27307A', models: [[panel, 0, 8, 120], [box, 104, 0, 62]]}),
  'logo.png': logo([[panel, 0, 10, 96], [box, 76, 0, 50]]),
});
