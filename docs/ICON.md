# Dot Browser icons

## Marketplace

Upload **appdata/icon.png** directly as the cover. The file is a 1024 × 1024 opaque RGB PNG. The editable original is **appdata/icon.svg**. If the package includes a screenshots folder, upload those five simulator images separately.

Check that the cover URL returned by Kode is saved on the listing. Reopen the draft, inspect its cover and screenshots and compare the hosted files against the originals before submitting. Keep the receipt and hashes. Use [the project repository](https://github.com/LuisMars/dot-reader) in the GitHub field. The Kode catalog’s example publisher assumes Kode-owned repositories.

## KodeOS launcher

The display name is **Dot Browser**. The project ID remains **dot_reader**. The launcher artwork is stored separately from the firmware. Use the appdata folder with [KodeOS app tools](https://docs.kode.diy/internals/app-icon), or use one of the prepared folders on the storage card.

- **launcher-128/dot_reader/** contains the 128 px icon.
- **launcher-64/dot_reader/** contains the 64 px version for older launchers.

Keep the chosen folder’s app.json and icon.k64 together under `/.kode/appsdata/dot_reader/` on the card. Back up any custom icon first. Verify the name and round crop on the Dot before publishing.

## Rebuild from the repository

The package script needs Python with Pillow, the [KodeOS converter](https://github.com/kodediy/KodeOS/blob/9f12f01d8d2219031bc7983011772d3ba1a4c396/tools/kappdata.py), zip and unzip. After editing the SVG, export it again with Inkscape. For screenshots, run the simulator tests and use ImageMagick with the optional flag below.

```bash
inkscape appdata/icon.svg --export-filename=appdata/icon.png --export-png-color-mode=RGB_8
./simulator.sh --test
./tools/pack_icons.sh /path/to/KodeOS/tools/kappdata.py --screenshots
```

The script verifies the cover, metadata, launcher digests, alpha planes and file sizes. Extract `build/dot-browser-icons.zip` and run `sha256sum -c SHA256SUMS.txt` inside the extracted folder to verify the contents.
