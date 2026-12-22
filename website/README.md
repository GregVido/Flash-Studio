# Flash Studio website

Build FlashTool in Release x64 first, or set `FLASHTOOL` to a recent executable. In this directory, run `npm ci`, then `npm run build`. Serve `dist` over HTTPS with the WebAssembly MIME type `application/wasm`.

The build converts the three demo SWFs in this repository. A local production media folder at `artifacts/site internet/public` supplies optional MP4 recordings and cached demos. Set `FLASHTOOL` explicitly to rebuild the demos. Without MP4s, the walkthroughs use the GIFs from `docs/media`.

Run `npm run dev` for the editable site. With Edge and the MP4 recordings available, `npm test` exercises both languages, mobile widths, the mascot and walkthrough playback.
