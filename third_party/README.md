# Dépendances intégrées

- `zlib/` contient les fichiers nécessaires à la compression et à la décompression zlib v1.3.2. La licence est reproduite dans `zlib/LICENSE`. [Code source](https://github.com/madler/zlib/tree/v1.3.2)
- `lzma/` contient le décodeur et ses en-têtes de 7-Zip 26.01. Les avis de domaine public d’Igor Pavlov figurent dans les fichiers. [Code source](https://github.com/ip7z/7zip/tree/26.01/C)
- `lzma-js/` contient LZMA-JS 2.3.2, utilisé par les exports HTML5. La licence MIT est incluse avec le code et dans le module exporté. `node scripts/update-web-lzma.mjs` régénère le module à partir de la source avec esbuild. [Code source](https://github.com/LZMA-JS/LZMA-JS)
