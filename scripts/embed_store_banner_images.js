#!/usr/bin/env node

const fs = require("node:fs");

const [sourcePath, outputPath, iconPath, roundPath, timePath, roundFramePath,
  timeFramePath] = process.argv.slice(2);
if (!sourcePath || !outputPath || !iconPath || !roundPath || !timePath ||
    !roundFramePath || !timeFramePath) {
  throw new Error("Expected source, output, icon, screenshots, and frame paths");
}

function dataUrl(path, mimeType) {
  return `data:${mimeType};base64,${fs.readFileSync(path).toString("base64")}`;
}

const source = fs.readFileSync(sourcePath, "utf8");
const embedded = source
  .replace("icon.svg", dataUrl(iconPath, "image/svg+xml"))
  .replace("../../screenshots/store/gabbro/02-light.png",
    dataUrl(roundPath, "image/png"))
  .replace("../../screenshots/store/emery/04-scenes.png",
    dataUrl(timePath, "image/png"))
  .replace("repebble-gabbro.png", dataUrl(roundFramePath, "image/png"))
  .replace("repebble-emery.png", dataUrl(timeFramePath, "image/png"));

if (embedded === source || embedded.includes("../../screenshots/") ||
    embedded.includes("repebble-") || embedded.includes('href="icon.svg"')) {
  throw new Error("Banner image placeholders were not fully replaced");
}

fs.writeFileSync(outputPath, embedded);
