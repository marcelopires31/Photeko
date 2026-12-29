# Photeko manual

Photeko turns photos and video clips into videos with music, motion and titles, for social networks, school work
and personal memories. This manual uses the names shown in the English interface. Photeko opens in your system's
language; to force English run `LANGUAGE=en photeko`, and for Brazilian Portuguese `LANGUAGE=pt_BR photeko`.

## How Photeko works

A Photeko video is a sequence of **slides** (photos or video clips) with **transitions** between them, **titles** and
**logos** on top and **music** underneath. The usual path is:

1. **Bring in media:** photos, clips and music come in through the *Media* tab or the *Add pictures*, *Add video* and *Add music* buttons.
2. **Arrange:** each photo or clip becomes a slide. Change the order and length in *Thumbnails* or on the *Timeline*.
3. **Bring it to life:** choose transitions (*Transition* tab) and camera moves (*Motion* tab).
4. **Write:** ready-made titles (*Text* tab) become layers on tracks T1 and T2; drag and resize them in the preview.
5. **Brand it:** add logos (*Effects* tab) and festive effects.
6. **Add sound:** music on tracks A2–A4, with fades and effects; clips can keep their own sound.
7. **Check and export:** watch the preview (Space) and click *Export*. The video comes out just as you saw it.

## 1. Getting started

1. Open Photeko. Without a project, the **welcome screen** asks *What kind of video do you want to create?*
   - **Social networks and news:** vertical and square formats, news and quote templates, dynamic transitions.
   - **School and academic work:** class and report formats, title and reference templates, calm transitions.
   - **Personal, family and trips:** date and place templates, every kind of transition.
   - *More formats* shows the extra formats (4K, Web, e-mail, DVD...).
   - *Show every option* starts in Full HD with no filter on formats, templates or transitions.
   - To stop seeing this screen, untick *Show this screen when Photeko starts*.
2. Pick a format. The editor opens already set up; you can change everything later in **Video properties**.
3. Click **Add pictures** and choose the images (Ctrl or Shift select several).
4. Click **Add music** to add one or more songs.
5. Click **Export**, choose the file name and wait for the bar to reach 100%.

Save the project (Ctrl+S) to continue later. New projects use the `.photeko` extension. Older `.img` projects
(including Imagination's) still open.

## 2. The window

- **Top bar:** on the left new, open, save, **Add pictures**, **Add video**, **Add music** and **Video properties**; on the
  right the **preview** button (play), **Save image**, **Export** and the ☰ menu (every other command and the keyboard shortcuts).
- **Preview** in the centre. Under it is the **player**: back to the start, back 5 s, play/pause, forward 5 s and the
  clock (*current time / length*). **Pause** keeps your place: playing again continues from there, even in the middle of a
  transition. At the end, the next play starts from the beginning. Keys: **Space** (play/pause), **K** (pause),
  **L** (play) and **J** (back 5 s), as in Kdenlive. Space works anywhere in the window, even with a button focused;
  it only types a space while you are writing in a text field.
- **Right panel** with the *Media*, *Video*, *Audio* and *Messages* tabs. *Video* has four tabs: Transition,
  Motion, Text and Effects.
- **Bottom:** *Thumbnails* (the list of slides) or *Timeline*. Switch with the two buttons.
- The *Messages* tab shows warnings and errors (for example, transitions that did not load).

## 3. Slides, photos and clips

### Project media

The **Media** tab keeps every photo, video and song of the project, outside the timeline (like Kdenlive's project bin).
Each item has a thumbnail (or an icon, for videos and music) and, for music, its length.

- **Import…** only adds the files to the list, without touching the timeline. You can also drag files from the file
  manager onto the list.
- The *Add pictures*, *Add video* and *Add music* buttons at the top still put things straight on the timeline, and the
  file also shows up in the list.
- **Drag from the list to the timeline:** photos and videos on track **V1** go between the slides, where you drop them
  (a blue line shows where). Music on **A2, A3 or A4** starts at the time where you drop it, on that track.
  You can select several items (Ctrl or Shift) and drag them together.
- **Double-click** or **Put on the timeline** adds the selected items at the end.
- **Remove from the list** only takes them off the list: what is already on the timeline stays there.
- The filter on the right shows only pictures, only videos or only music.
- The list is saved in the project.

Each photo or clip is a **slide**. In the thumbnail list, drag to change the order; use the ☰ menu to copy, paste,
rotate, flip and delete. There is also the **empty slide** (solid colour or gradient), useful for backgrounds.

- **Phone photos** come in the right way up: Photeko reads the orientation saved by the camera and rotates (or flips)
  the photo when importing.
- ☰ → *Slide* → **Sort by date taken** puts the slides in the order the photos were taken (date saved by the camera;
  when it is missing, the file date). Empty and text slides stay right after the slide that was before them.
  Ctrl+Z undoes it.
- Photos that do not fill the frame (for example a portrait photo in a landscape video) can get a **blurred background**
  made from the photo itself instead of black bars: *Video properties* → *Blurred background for photos that do not fill the frame*.

### Video clips
**Add video** (or ☰ → *Import video clips*) puts a clip in as a slide, mixed with the photos, with transitions and
templates. In the *Video clip* section (Text tab):
- **Model:** full frame, interview (card on a dark stage), cinema or social (blurred background).
- **Name, Subtitle and Corner mark:** animated lower third and a mark in the top-right corner (use `;` for a new line).
  When you type the first text, this caption becomes a blue layer on track **T1** (about 6 s from the start of the clip):
  you can drag it, change its length, move it to T2 or delete it. When you split a clip, the caption stays on the first part.
- **Start / End:** trim the clip. **Split at (s)** + **Split** cuts the clip into two slides, and you can put photos in between.
- **Use the clip's own sound**, with **Clip volume** and **Music (%)**, the volume of the background music while the clip
  plays (0 = music muted, 100 = not lowered). The clip's sound plays in the preview and in the exported video.

### Clip speed and effects

In the same section, **Speed and effects** changes the clip's pace. The part of the file (Start and End) stays the same:
the clip gets longer or shorter on the timeline, and what comes after it follows by itself.

- **Speed (%):** 100 = as recorded, 50 = slow motion, 200 = twice as fast (from 10 to 400). The **¼× ½× 1× 2× 4×** buttons
  pick the most used speeds.
- **Keep the pitch of voices** (on): voices keep their normal tone at any speed. Off, the sound follows the speed, like a
  tape: slower sounds deeper and faster sounds higher.
- **Freeze at start (s)** and **Freeze at end (s):** the first or the last frame holds still for that long, in silence.
  To freeze in the middle of a clip, split it there and freeze the end of the first part.
- **Play (times):** repeats the part, one right after the other (up to 20).
- **Play backwards:** the clip plays in reverse, its sound too. Photeko prepares a reversed copy in the background
  (in `~/.cache/photeko/reversed`); until it is ready, the preview plays forward. Export waits for the copy.
- **Boomerang (forward, then back):** plays the part forward and then backwards, like the boomerang of phone cameras.
  Combine it with *Play (times)* to repeat the back and forth.
- On the timeline the clip shows a tag with the effect (for example *50%*, *2×*, *Reverse*, *Boomerang · 2×*, *Freeze*).
- **Split** works on fast, slow or reversed clips. Clips that repeat or play as a boomerang can't be split: set *Play* to
  1 time and turn off *Boomerang* first.
- Everything applies to the preview and the exported video, is saved in the project and can be undone with Ctrl+Z.

## 4. Transition tab

- Choose the transition in the grid (thumbnails by family; **Random** picks one). The *Modern* and *Cinematic* families
  are the most recommended.
- **Cinematic:** *Blur Dissolve* (blurs and dissolves), *Light Leak* (warm film flare), *Zoom Through* (zoom dive with a trail),
  *Glitch* (digital glitch with split colours), *Parallax Slide* (the new photo slides in with a shadow over the old one),
  *Page Curl* (page turn), *Slice Reveal* (strips rising in a cascade), *Golden Flare* (a golden flare crossing the screen),
  *Film Burn* (film burn with warm edges), *Camera Flash* (white camera flash), *Bokeh Lights* (blurred lights that grow
  and fade), *Light Sweep* (a band of light sweeping the photo), *Prism Split* (zoom with red and blue ghosts) and
  *Dip to Black* (fades to black and back).
- The classic transitions (bars, clock, diamond, etc.) now start and end smoothly instead of moving at a constant speed.
- **Transition speed:** Fast, Normal or Slow (1, 4 or 8 seconds), or **any length** from 0.5 to 10 s in the field next to
  them (0.1 s steps). With a custom value, none of the three buttons is selected.
- **Slide duration in sec:** how long the picture stays on screen.
- **Apply transition and speed to all slides** copies the current slide's choices to every slide.

### Effect packs

Effect packs add transition families without rebuilding Photeko.

- **Install:** ☰ menu → *Slideshow* → **Effect packs…** → **Install pack…** and choose the `.zip` (or `.tar.gz`) file.
  From a terminal: `photeko --install-pack file.zip`.
- **With source code:** Photeko compiles the pack on this computer. It needs `gcc`, `pkg-config` and the cairo and GLib
  development files. If anything is missing it says exactly what, and the command to install it
  (on Debian/Ubuntu: `sudo apt install build-essential pkg-config libcairo2-dev libglib2.0-dev`).
- **Already compiled:** Photeko checks that the plugin fits this computer (32/64 bits and processor) and warns that a
  compiled pack is a program: only install packs from people you trust.
- The new transitions show up **right away**, in their own family after *Cinematic*. If the pack has no thumbnails,
  Photeko draws the picture and the animation of each transition.
- Each pack uses its own range of transition numbers (1000 and up). Photeko refuses to install two packs that share
  numbers, because projects store each slide's transition by number.
- **Remove:** select the pack and click **Remove**. Slides that use its transitions keep working until Photeko closes;
  when the project is opened again without the pack, they have no transition and the Messages tab says which pack is missing.
- Packs live in `~/.photeko` (plugins, thumbnails and a copy of the source code).
- **Make your own pack:** the `effect-packs` folder in Photeko's source has a commented template, the `make-pack.sh`
  script and the *Cinematic Extras* demo pack (Whip Pan, Spin Zoom, Luma Fade and Shake Impact). See
  `effect-packs/README.md`.

## 5. Motion tab

One click applies a motion to the selected slides: **Zoom in**, **Zoom out**, **Pan** (left, right, up, down),
**Fill** (zoom until the frame is covered, with no bars; then drag the picture in the preview to choose the visible part)
and **No motion**. **Strength (%)** sets how far it moves. **Apply to all slides...** repeats the effect on every slide.
*Advanced: stop points* holds the manual motion controls (Ken Burns).

## 6. Text tab

- **Template:** titles are **layers** on the **T1** and **T2** tracks of the timeline, each with its own start and length
  (see section 10). With a slide selected and no title over it, choosing a template here creates a title over that slide
  (from the marked time, if it is inside the slide). With a title selected (click it on the timeline), this panel edits that
  title; choosing *None* removes it. Fill in *Headline*, *Caption*, *Brand* and *Credit*. There are 16 templates (news,
  big statement, quote, lower third, title card, date and place, references, rolling credits, elegant title, colour block,
  minimal, cinema, chapter number, sticker, Polaroid and call to action). Templates are filtered by the kind of video you chose.
- **Accent colour, Text colour, Font, Size (%), Effect** (shadow, outline, glow). Position and size are set right in the
  preview (see *Move and resize in the preview*, below); **Reset text position** puts the title back in its original place.
- **Animation:** *Smooth* (default: fades in rising slightly, fades out), *Fade*, *Slide up*, *Zoom* or *None*.
- **Starts at (s)** and **Stays for (s):** when the title comes in and how long it stays. A title can span transitions and several slides.
- Further down is the slide's free text (caption with bold, italic, colour, alignment, borders and position).

### Move and resize in the preview

Text and logos are adjusted right in the preview, with no option to switch on:

- **Click** a title, the slide text, a clip caption or a logo to select it: a blue outline appears.
- **Drag** to move it. Near the margins, the edges or the centre of the frame it **snaps**, and a pink line shows where.
  Hold **Shift** to move freely, without snapping.
- **Pull a corner** (the small white squares) to change the size; the opposite corner stays put. This works for titles and
  logos; the size of the slide text is still its font size.
- **Arrow keys** move it 1 pixel; with **Shift**, 10 pixels. **Esc** clears the selection.
- In a clip caption, the **name** (lower third) and the **corner mark** move independently.
- Clicking outside any text or logo still pans the photo (when it is zoomed in), as before.
- Everything can be undone with **Ctrl+Z**, is saved in the project and appears in the exported video exactly where it was in the preview.

## 7. Effects tab

- **Background blur:** keeps people sharp and blurs the rest (portrait mode). Set the *Strength*. The first time, an AI model
  (about 200 MB) has to be downloaded: the installer does it, or run `photeko-setup-blur` in a terminal.
- **Logos:** turns the brand kit logo on or off for this video and lets you **add more logos** (sponsors, partners, a seal).
  In **Add logo...** choose one or more images (a PNG with a transparent background works best). Each logo has an **opacity**
  and, if you want, a time window (**From** ... **to** ... seconds; *to 0* = until the end of the video). Place and resize it by
  dragging in the preview; **Delete** (with the logo selected in the preview) or the **×** button removes it.

### Festive effect and special dates
In the **Effects** tab, the **Festive effect** section draws animations over the picture (under the text), fading in and out:
falling snow, Christmas lights, confetti, fireworks, golden sparkles and rising balloons. **Amount** sets the intensity. The
effect is saved per slide and shows in the preview and the exported video.
In the **Text** tab, the **Christmas message**, **New Year message** and **Birthday** templates come with a frame, ornaments and
sample text, and switch on a matching effect (snow, fireworks or confetti). You can change or remove the effect later.

### Clip sound and language
The sound of video clips plays in the preview together with the music. On the **timeline**, right-click a clip's **Clip sound**
bar to set fade in/out, volume, normalising and effects (bass, treble, clean voice, compressor, echo, mute), just like music.
To change the program's language, open the menu (☰) → **Language** → *System default*, *English* or *Português (Brasil)*.
The change takes effect the next time Photeko opens.

### Undo, tracks and selection
**Ctrl+Z** undoes and **Ctrl+Y** (or Ctrl+Shift+Z) redoes; there is also the **Edit** menu. The history keeps up to 60 steps
and is cleared when a project is opened or created.
The timeline has **three music tracks**: songs that overlap in time move to the track below by themselves, so you only need
to drag one song over another to hear both together. After the first edit on the timeline, each song **stays on its track**
(A2, A3 or A4), as in Kdenlive; to change track, drag the song up or down. With the **Range** tool (timeline tool menu),
drag over any track to mark a stretch; then use **Split** or **Delete**. Click a music track first to act on it only.
Each sound (music or clip sound) comes onto the timeline at its original volume; the music does **not** lower itself when a
clip starts. If the clip and the music play together and you want to silence a part, split the clip and use **Mute** in the
right-click menu of the *Clip sound* bar, or lower the volume.
Sound is played with ffplay (it comes with ffmpeg).

## 8. Brand kit

☰ → *Brand kit (logo, colour, font)...*: choose the logo (a PNG with a transparent background works best), the corner, the size,
the opacity, the accent colour and the font. The logo shows on every frame and in *Save image* when *Show the logo in this video*
is ticked (per project). The colour and font apply to new templates. The kit is stored in `~/.config/photeko/brand.ini`.
The logo can also be **dragged and resized in the preview**; that position is kept per project. Changing the corner or the size
in the brand kit puts the logo back in the chosen corner.

## 9. Music

- The panel's *Audio* tab lists the songs in playing order (add, remove, move up and down), with the total time and the length of the *final fade*.
- Songs with different sample rates are flagged; Photeko offers to convert them when exporting.
- **Timeline:** drag a song to choose where it starts (a white outline marks a manual start; gaps are silent), drag the small
  white dots at the corners to fade each song *in* and *out*, and double-click to go back to automatic.
  The waveform is the real one. All of this applies to the preview and the export, and is saved in the project.
- Music that runs past the end of the video is cut (the darkened part on the timeline).
- **Fit the photos to the music** (button in the *Audio* tab, or ☰ menu → *Slide*): gives every photo the same length so the
  video ends together with the last song. Clips and transitions keep their length, and titles stay at the same point of the
  slide they were on. Photos with motion use whole seconds. If the music is too short, Photeko says so. Ctrl+Z undoes it.
- Where a song is cut or split without a fade, Photeko adds a tiny fade (12 thousandths of a second) so the cut does not
  click. The same goes for the sound of trimmed clips.
- Songs can also be dragged from the **Media** tab straight onto the track and time you want.

## 10. Timeline

Click **Timeline** (at the bottom). The **divider** between the preview and the timeline can be dragged up or down; if the
timeline is smaller than the tracks, scroll the mouse wheel over the track names (or use the bar on the right) to see the
lower ones. The rows, from top to bottom:
1. Time **ruler**. During the preview, a yellow marker follows playback.
2. **Slides:** width = length. The hatched part before each slide is the transition. Labels show Motion, Clip and Blur.
3. **T1 and T2 – Titles:** each title (orange) or clip caption (blue) is a layer with its own start and length. T2 is on top of T1.
4. **Clip sound** (teal) and **music** (pink).

What you can do with the mouse:
- Drag the **right edge of a slide** to change its length (0.1 s steps; clips cannot run longer than the video).
- Drag the **edge of the transition** to change its length, from 0.5 to 10 s, in 0.1 s steps.
- Drag the **body of the slide** to change the order (a turquoise line shows where it lands).
- **Titles:** click a title to edit it in the side panel (Text tab). Drag it to change when it comes in (with snapping, it sticks
  to the edges of slides, songs and markers), drag its **edges** to change the start and end, and up/down to switch between T1
  and T2. **Right-click** an empty place on T1/T2 → *New title here* (choose the template); on a title → *Duplicate* or
  *Delete title*. **Double-click** an empty place to create a lower third there. **Delete** removes the selected title; the
  **Razor** cuts a title in two. Ripple, Spacer and Extract zone carry along the titles that come after.
- Drag **songs** and **fade dots** (section 9).
- **Timeline player:** the ⏮ (start), ▶ / ⏸ (play/pause) buttons and the clock are on the timeline bar. Playback (with music)
  starts at the marked time.
- **Click the ruler** to mark a time: a turquoise line appears and playback starts from there (slide, motion and music follow).
- **Select a stretch:** drag on the ruler. The turquoise band shows the length; **Split** cuts at both ends and **Delete**
  removes the stretch from the selected song (or, with nothing selected, from the clip that contains it or the only song at that
  point). **Esc** clears the selection.
- **Cut (Split):** with a time marked, the **Split** button (key **S**) cuts the video clip into two slides, or the song (if a
  track is selected, that one is cut). Each part can be dragged, trimmed by its edges or deleted.
- **Delete:** select a piece of music (click it: turquoise outline) or slides and use **Delete** (key **Delete**). The other
  pieces of music stay where they were; drag them if you want to close the gap.
- **Audio effects (right-click):** right-click a music track. The menu has *fade in* and *fade out* (in seconds), **volume**
  (−30 to +12 dB), **Normalize loudness** (brings the track to −16 LUFS) and the effects boost bass, boost treble, clean voice
  (removes hum and hiss), balance loud and quiet parts, echo and mute. The changes apply at once, in the preview and the export,
  and are saved in the project. The track gets an [FX] mark. When you split a track, both parts keep the effects.
- **Trim music:** drag the left or right edge of a track to cut its beginning or end.
- **Ctrl + mouse wheel** zooms; the wheel scrolls; **Fit** fits everything on screen. Clicking a slide selects it.

### Kdenlive editing tools

The timeline bar has a **tool menu** (it starts on *Selection*), the **Snap** button and the **Marker** button. Left of each
track is a **header** with its name (V1 Slides, T1/T2 Titles, A1 Clip sound, A2–A4 Music), the **speaker** (mutes the track in
the preview and the export) and the **padlock** (locks the track: nothing can be moved, trimmed or cut on it). All of this is
saved in the project.

| Tool | Key | What it does |
|---|---|---|
| **Selection** | Esc | The normal behaviour: move, trim, drag titles and music (also between tracks A2–A4). |
| **Range** | – | Dragging over any track selects a stretch (the old *Select* button). |
| **Razor** | X | A red line shows where it will cut; a click cuts the video clip or the song at that point. **Shift+click** cuts every track at the same time. Photos are not cut. |
| **Spacer** | M | Drag to push **all the music after the pointer** (and the markers) forward or back. With **Ctrl**, only the music track under the pointer. It does not let a song run over the previous one. |
| **Ripple** | – | Dragging the edge of a slide (or a transition) changes its length and **the music and markers after it follow**. On the edge of a song, the following pieces on the same track follow. |
| **Roll** | – | Drag the cut between two neighbouring slides (or two touching pieces of music): one gets longer and the other shorter, and the **total length does not change**. On clips, the second one's in-point follows. |
| **Slip** | – | Drag a video clip (or a piece of music) to choose **which part of the file plays**, without changing its place or length. The thumbnail is redrawn when you let go. |

- **Snap:** when it is on (the default), dragged edges stick to the start, to the edges of slides, titles and songs, to the
  marked time and to the markers; a white line shows where it stuck.
- **Markers:** **G** (or the *Marker* button) adds or removes a marker at the marked time. Right-click the marker on the ruler
  to name it, go to it or delete it; right-clicking an empty place on the ruler shows *Add marker here*.
  **Ctrl+Left/Right** jumps from marker to marker.
- **Zone (I / O):** **I** marks the start and **O** the end of a zone at the marked time (it stays until you press **Esc**).
  **Z** *lifts* the zone (deletes and leaves the gap, like *Delete*). **Shift+X** *extracts* the zone: it removes the stretch
  from **every** unlocked track and pulls what comes after to the left — songs are cut, clips lose that stretch, photos get
  shorter (0.5 s minimum) and slides that were entirely inside the zone are deleted.
- **Shift+Delete** on a selected song deletes the piece and closes the gap on its track.
- **Smooth preview:** the preview sound is prepared in the background (the status bar shows *Preparing the sound of the
  preview...*) and the clock only starts when it is ready; if nothing changed, the same sound is reused and the preview starts
  at once. Preview frames are drawn at the size of the preview area (transitions like the *Cinematic* ones are much lighter).
  The next photo is loaded while the current slide plays and the video clip starts being read during the transition, so
  changing slides no longer stops playback.
- **Navigation:** Home/End (start/end), Left/Right (one frame), Shift+Left/Right (one second), Alt+Left/Right or Up/Down
  (previous/next edit point), + and − (zoom). **Shift+R** also splits at the marked time (Kdenlive shortcut); **S** still splits as before.

## 11. Video properties (video format)

Choose **where you will publish** and Photeko sets the format, size, frames per second and quality:
YouTube Full HD and 4K, Reels/TikTok/Shorts (9:16), WhatsApp status and Stories, Instagram feed (4:5), square post (1:1),
class or presentation (HD 720p), Web/Moodle/Wikipedia (WebM), e-mail or chat (480p), DVD (VOB, PAL 4:3) or custom.
Options:
- **Blurred background for photos that do not fill the frame** (instead of black bars).
- **Normalise audio loudness** (about −16 LUFS, as the platforms do).
- **End slideshow with blank slide.**
- **Advanced:** format (MP4 H.264, WebM VP9, MP4 H.265 and the older ones), size, frames per second and quality.

## 12. Export

**Export** opens a window with the file name (and folder), a summary of the video and the progress bar. You can pause or cancel.
When it finishes, **Show in folder** opens the file's location. 4K videos and slow transitions take longer.

- **Export subtitles (.srt)** (☰ menu): the text of each slide becomes a subtitle with the right timing, for YouTube, Moodle and accessibility.
- **Save image:** saves the selected slides (or all of them) as PNG or JPEG, at the project size or double (2×), with the template,
  text and logo. Great for posts, covers and thumbnails.
- **Only the marked zone (I/O):** when a zone is marked on the timeline (**I** and **O** keys, or dragging on the ruler), the
  export window offers to export just that stretch, with the right sound. Good for sending a piece, a teaser or a cut to review.
- **Export animated GIF...** (☰ menu → *Slideshow*): makes a GIF without sound from the project, 320 to 800 pixels wide and
  10 to 20 frames per second, with an optimised colour palette. GIFs get big quickly: mark a few seconds with I and O
  (the zone option is on by default for GIFs).
- **Save the cover (marked frame)...** (☰ menu → *Slideshow*): saves the frame at the time marked on the ruler, exactly as it
  comes out in the video (the right frame of a clip, the titles and logos of that moment), as JPEG or PNG, at the project
  size, 1280 wide (YouTube thumbnail) or double.

## 13. Useful shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+N / Ctrl+O / Ctrl+S | New / Open / Save |
| Ctrl+W | Close the slideshow |
| Ctrl+Enter | Export the video |
| Ctrl+P | Video properties |
| Ctrl+? | List of shortcuts (☰ menu → *Help* → *Keyboard shortcuts*) |
| Space | Play / pause the preview with music (continues where it stopped) |
| J / K / L | Back 5 s / pause / play |
| Delete | Delete the selected slides |
| Ctrl+A / Ctrl+Shift+A | Select all / select none |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, copy and paste slides |
| Ctrl+F, Ctrl+U, Ctrl+R | Flip, rotate left, rotate right |
| F11 | Full screen |
| Ctrl + mouse wheel (timeline) | Zoom |
| Ctrl+Z / Ctrl+Y | Undo / redo |

On the timeline (after clicking it): **X** Razor, **M** Spacer, **Esc** Selection, **S** or **Shift+R** Split, **Delete** Delete,
**Shift+Delete** delete and close the gap, **G** marker, **I/O** zone, **Z** lift zone, **Shift+X** extract zone,
**Ctrl+←/→** markers, **Alt+←/→** edit points, **Home/End**, **←/→** one frame, **+/−** zoom (see section 10).

Some of the shortcuts above come from Imagination and have not all been tested in Photeko with GTK 4 yet.

## 14. Common problems

- **Photeko closed by itself or the power went out:** while there are unsaved changes, a copy is written every minute to
  `~/.local/share/photeko/recovery`. The next time you open Photeko it asks whether you want to recover your work
  (with the time of the copy). After recovering, the project is marked as unsaved: save it. The copy is deleted when the
  project is saved or closed, or when Photeko is closed normally.
- **No transitions show up:** open the *Messages* tab. Almost always `sudo make install` was not run.
- **The exported video has no clip sound:** the clip must have audio and *Use the clip's own sound* must be ticked.
- **Automatic blur does not work:** run `photeko-setup-blur` (it needs the internet).
- **Preview without sound:** the preview plays sound with `ffplay`, which comes with `ffmpeg` (or, without it, with SoX's `play`).
  Check that `ffmpeg` is installed.
- **Fonts:** *Anton* and *Archivo Black* (Google Fonts) go well with the templates. Without them, a similar system font is used.

## 15. Credits

Photeko is developed by **Marcelo Pires** (https://github.com/marcelopires31): the GTK 4 version and the new features
(timeline, clips, title layers, logos, cinematic transitions, effect packs and export) are his work. Photeko is based on
**Imagination 3.6**, by Giuseppe Torelli and contributors, under the GNU GPL (file `COPYING`).
