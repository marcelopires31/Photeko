# Photeko

**Photeko** is a lightweight **video editor and slideshow maker** for Linux, written in C with **GTK 4**.
Cut and trim video clips on a Kdenlive-style timeline, mix them with photos, music, titles,
logos and transitions, and export a video ready for YouTube, Instagram, TikTok, WhatsApp,
classes or the family.

Photeko is developed by **Marcelo Pires** ([@marcelopires31](https://github.com/marcelopires31)).
It is based on **Imagination 3.6** by Giuseppe Torelli and contributors, and is distributed
under the GNU GPL (see [`COPYING`](COPYING)). The original copyright notices are kept.

*Em português:* [README.pt_BR.md](README.pt_BR.md) · [Manual do usuário](MANUAL.pt_BR.md)

## Features

### Editing
- **Photos and video clips on the same timeline.** A clip becomes a slide, so it can use
  transitions and titles. Trim it with *Start*/*End*, split it in two, and keep its own sound
  (the music ducks while it plays). Clip layouts: full screen, interview card, cinema, social.
- **Project media panel:** a bin with the project's photos, videos and music. Drag items
  straight onto the timeline.
- **Kdenlive-style timeline** (still GTK, same interface): selection, range, razor (X), spacer (M),
  ripple, roll and slip tools; snapping; markers (G); I/O zone with lift (Z) and extract (Shift+X);
  track headers with mute and lock; three music tracks; navigation by frame, second and edit point.
- **Undo/redo** (Ctrl+Z / Ctrl+Y) and **autosave with recovery** after a crash.
- **Sort slides by date taken**; photos are rotated by their EXIF orientation.

### Titles, text and logos
- **Title layers** on tracks T1 and T2, each with its own start and length; they can span
  transitions and several slides.
- **Templates:** news, quote, centred phrase, title band, cover page, elegant, colour block, minimal,
  cinema, chapter number, sticker, Polaroid, call to action, rolling credits, Christmas, New Year,
  birthday and more. Each text has its own font, size, colour and effect (shadow, outline, glow),
  plus entrance animations.
- **Direct editing in the preview:** click a title, the slide text, a clip caption or a logo and
  drag it. Pull a corner to resize. It snaps to the margins, edges and centre with guide lines
  (Shift turns snapping off); arrow keys nudge it.
- **Several logos per project**, each with its own opacity and optional time window, plus a
  **brand kit** (logo, accent colour and font reused across projects).
- **.srt subtitle export** for accessibility and video platforms.

### Transitions and effects
- Modern and **Cinematic** transition families (Blur Dissolve, Light Leak, Zoom Through, Glitch,
  Parallax Slide, Page Curl, Slice Reveal and more), alongside the classic Imagination transitions.
  Transition length is free (0.5–10 s).
- **Effect packs:** extra transition families installed from a `.zip`, either precompiled or as
  source that Photeko compiles on install. See [`effect-packs/`](effect-packs) for a template and a
  demo pack.
- **Motion presets** (Ken Burns zoom and pan), **fill the frame** without black bars, a
  **blurred background** for photos that do not fill the frame, and an optional **AI portrait blur**.
- **Festive overlays:** snow, lights, confetti, fireworks, sparkles and balloons.

### Preview and export
- Smooth preview with play/pause (Space), J/K/L shuttle and a clock.
- **Export presets:** YouTube Full HD and 4K, Reels/TikTok/Shorts (9:16), Stories and WhatsApp status,
  Instagram feed (4:5), square (1:1), HD 720p and SD 480p.
- **Formats:** MP4 H.264 + AAC (default), WebM VP9 + Opus, MP4 H.265/HEVC, plus the older formats.
- **Loudness normalisation** (about −16 LUFS) so your video is not quieter or louder than others.
- **Save image:** export slides as PNG or JPEG (1× or 2×) for social media posts and carousels.
- What you see in the preview is what you get in the exported video.

### Interface
- Welcome screen: *What kind of video do you want to create?* (social media, school/academic,
  personal). Formats, templates and transitions are filtered to match, and can be changed later
  in *Video properties*.
- English and Brazilian Portuguese interface (follows the system language; switch it in the
  *Language* menu or with `LANGUAGE=en photeko`).

## Build and install

On Ubuntu 24.04 or newer:

    sudo apt install build-essential libgtk-4-dev libsox-dev intltool pkg-config \
         xsltproc ffmpeg libtool adwaita-icon-theme

    ./configure --prefix=/usr/local
    make -j$(nproc)
    sudo make install        # required: installs the transitions and the icons

Run: `photeko`

### What goes where
`bin/photeko`, `lib/photeko/*.so` (transitions), `share/photeko/pixmaps`,
`share/applications/photeko.desktop`, `share/icons/hicolor/*/apps/photeko.*`,
`share/doc/photeko`, `share/locale/*/LC_MESSAGES/photeko.mo`.

### If the transitions do not show up
Open the **Messages** tab: it lists the folders searched and the error for each plugin.
The most common cause is not having run `sudo make install`.

## Compatibility
- New projects are saved as `.photeko`. Old `.img` projects, including Imagination's, still open;
  the internal format is unchanged, so a `.photeko` renamed to `.img` opens in Imagination.
- Imagination's window settings (`~/.config/imagination/imaginationrc`) are read on the first run;
  after that Photeko uses `~/.config/photeko/photekorc`.

## Known limitations
- The GTK 4 file chooser has no image preview.
- The clip's own sound needs `ffmpeg`/`ffprobe`.
- The current icon is provisional.

## Credits and licence
**Photeko** — © 2026 Marcelo Pires ([@marcelopires31](https://github.com/marcelopires31)): the GTK 4 port
and all the new features (timeline editing, video clips, title layers and templates, logos and direct
editing in the preview, cinematic transitions, effect packs, export presets, the media panel and the
Ubuntu packaging).

**Imagination** — © 2009–2019 Giuseppe Torelli and contributors ([imagination.sf.net](http://imagination.sf.net)),
the slideshow maker Photeko is based on.

Photeko is free software under the **GNU General Public License** (version 2 or later).
See [`AUTHORS`](AUTHORS) and [`ChangeLog`](ChangeLog).
