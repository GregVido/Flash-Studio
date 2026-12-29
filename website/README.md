# SWF Nova website

Build FlashTool in Release x64 first, or set `FLASHTOOL` to a recent executable. In this directory, run `npm ci`, then `npm run build`. Serve `dist` over HTTPS with the WebAssembly MIME type `application/wasm`.

The build converts the AVM1 Lab to both JavaScript and WebAssembly. It checks the source SWF digest against the [measured results](../benchmarks/avm1/results.json). Run the [three-engine lab](../benchmarks/avm1/README.md) before publishing updated numbers. Use `?demo=LegacyWasm` or `?demo=LegacyJS` to open a specific export. The page also includes the AVM2 Lab and two games. The build regenerates all three demos. The AVM2 snapshot retains the hash of the measured movie. When the current demo has updated artwork, `demoSwfSha256` records its separate hash. The French and English SWF Nova recordings live in `public`. The walkthroughs fall back to the GIFs in `docs/media` when needed.

Run `npm run dev` for the editable site. With Edge installed, `npm test` exercises both languages, mobile widths, the mascot, walkthrough playback and both AVM1 exports, including their keyboard controls.
