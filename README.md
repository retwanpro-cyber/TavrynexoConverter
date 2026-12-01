# Tavrynexo Converter
Offline media converter for Windows 10/11. C++17 + Win32 + GDI+ (custom modern UI, dark/light, RTL).
Languages: English, Français, Español, العربية, 中文.

## Build (GitHub Actions)
1. Upload the contents of this zip to a GitHub repository (keep the `.github` folder).
2. Actions → "Build Tavrynexo Converter" → Run workflow (or push to main).
3. Download the artifact `TavrynexoConverter-win64`: it contains `TavrynexoConverter.exe` + `ffmpeg\ffmpeg.exe`
   (the local conversion engine, bundled by the workflow). Keep them together. No internet needed at runtime.

## Phase 1 (this version)
Video: MP4, MKV, WebM, GIF, AVI/MOV/FLV/WMV/MPG/TS, extract audio, quality presets (Optimum, High, HEVC, 4K/1080/720/480, copy stream)
Audio: MP3, WMA, M4A, FLAC, WAV, AAC/AC3/OGG/OPUS
Image: WebP, JPG, PNG, ICO, BMP, GIF, TIF, TGA with resize presets and JPG/WebP quality
Queue with progress, stop, drag & drop, output folder options, shutdown/open-folder after finish, GPU decode (auto).

## Next phases
2: join/mux, cut/clip, watermark add/remove, audio mixer.  3: PDF/Office/eBook tools.  4: ISO/CSO, DVD/CD tools.

FFmpeg (GPL build by BtbN) is a separate program with its own license (see ffmpeg\LICENSE.txt).
