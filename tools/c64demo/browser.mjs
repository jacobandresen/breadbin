// browser - headless Chromium for the C64 Demo's dev scripts, without the
// background throttling that slows vc64web's frames to a crawl headless.
import puppeteer from '../studio/node_modules/puppeteer-core/lib/esm/puppeteer/puppeteer-core.js';

export const launch = () => puppeteer.launch({
  executablePath: process.env.CHROME || '/usr/bin/chromium',
  headless: 'new',
  protocolTimeout: 120000,
  args: ['--no-sandbox', '--autoplay-policy=no-user-gesture-required', '--mute-audio',
    '--disable-background-timer-throttling', '--disable-renderer-backgrounding', '--disable-backgrounding-occluded-windows'],
});
