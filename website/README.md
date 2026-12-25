# Flash Studio website

Build FlashTool in Release x64 first, or set `FLASHTOOL` to a recent executable. In this directory, run `npm ci`, then `npm run build`. Serve `dist` over HTTPS with the WebAssembly MIME type `application/wasm`.

The build converts the AVM1 Lab to both JavaScript and WebAssembly. It checks the source SWF digest against the [measured results](../benchmarks/avm1/results.json). Run the [three-engine lab](../benchmarks/avm1/README.md) before publishing updated numbers. Use `?demo=LegacyWasm` or `?demo=LegacyJS` to open a specific export. The page also includes the AVM2 Lab and two games. A local production media folder at `artifacts/site internet/public` supplies optional MP4 recordings and cached demos. Set `FLASHTOOL` explicitly to rebuild the demos. Without MP4s, the walkthroughs use the GIFs from `docs/media`.

Run `npm run dev` for the editable site. With Edge and the MP4 recordings available, `npm test` exercises both languages, mobile widths, the mascot, walkthrough playback and both AVM1 exports, including their keyboard controls.
