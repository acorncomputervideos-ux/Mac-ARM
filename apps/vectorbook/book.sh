#!/bin/sh
# The booklet's pages, out of book.html (original): apps/vectorbook/book.sh. Wants Playwright, a browser and ffmpeg.
cd "$(dirname "$0")" || exit 1
node -e '
const { chromium } = require("playwright");
(async () => {
    const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 600, height: 700 } });
    await p.goto("file://" + process.cwd() + "/book.html"); await p.evaluate(() => document.fonts.ready);
    const all = await p.$$(".p"); let n = 0;
    for (const e of all) await e.screenshot({ path: "pages/" + String(++n).padStart(2, "0") + ".png" });
    await b.close();
})();' || exit 1
for f in pages/*.png; do ffmpeg -v error -y -i "$f" -pix_fmt yuvj420p -q:v 3 "${f%.png}.jpg" && rm "$f"; done
