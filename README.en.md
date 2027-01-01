# ScoreVideoChan

[日本語](README.md) | English

![ScoreVideoChan banner. On the left, the name and a character with indigo hair holding a clapperboard. On the right, the editing window with a score, a keyboard, settings and a timeline](assets/banner.png)

ScoreVideoChan is a Windows app that turns [MuseScore Studio](https://musescore.org/) scores and MIDI files into videos. Open one and choose a template, and you get a video in which the score and the keys move with the music. The same piece also gives you vertical videos for YouTube Shorts, thumbnails, and a title and description for YouTube.

**[Download](../../releases)**

The app is available in English and Japanese. The [Japanese README](README.md) is the main one. Most of the pictures below show the Japanese interface.

## Features

![Golden bars fall through an indigo night onto a keyboard. The keys light up and sparks rise where the bars land. A card at the upper left shows the title, the rehearsal mark and a progress bar](assets/visualizer.gif)

- Opens .mscz and .mscx files directly. There are no images or audio to prepare, and the score looks as it does in MuseScore Studio.
- Makes videos from a MIDI file alone, without a score.
- Shows the score in three ways: one screen after another, as one unbroken line that scrolls with the music, or on screens that stand still while the notes appear as they sound.
- Splits the score into screens and times the changes for you. Rehearsal marks start a new screen, so the screens follow the sections of the piece.
- Has 13 visualizers that turn the notes into moving shapes, such as falling bars, ripples and cherry blossoms. Use them with the score or instead of it.
- Has 172 templates to choose from by their previews. 75 of them have a dark background.
- Changes to another template on the way. Divide the piece by measures, by time or at rehearsal marks, and a transition leads from one look to the next.
- Shows an 88-key keyboard below the score and lights up the sounding keys. The keys can be flat or solid, and louder notes can give taller and brighter light.
- Shows the title, the rehearsal mark, the progress, the time and the measure in a corner of the picture, if you like.
- Opens the video with an animated title and closes it with an end card: words of thanks and frames for other videos.
- Lets you replace the audio with a file from your DAW. The start is aligned for you, even if the file begins with silence. If its tempo is not that of the score, the score follows the audio from measure to measure.
- Exports the whole piece or only a part, chosen by measures or by time, in Full HD or 4K. Before it starts, the app points out what may be wrong, such as notes that are cut off or words that cover the score.
- Suggests lively parts of the piece for a Shorts video, and can fill its whole height with moving notes. A card at the end leads to the full video.

Your scores and videos are never uploaded. The app goes online only to check for updates and to download FFmpeg.

It also opens .msczchan files from [MuseChan](https://github.com/MqcCheeze/MuseChan), a fork of MuseScore Studio, without converting them.

## Requirements

- Windows 11 x64
- [MuseScore Studio 4](https://musescore.org/en/download). It reads the scores and makes the audio, so you need it for MIDI files too. To open .msczchan files you also need [MuseChan](https://github.com/MqcCheeze/MuseChan).
- [FFmpeg](https://ffmpeg.org/download.html#build-windows), used to export videos and to replace the audio. If your PC does not have it, the app's "Install" button downloads it (about 115 MB).

## Installation

1. Download `ScoreVideoChan-(version)-Setup.exe` from [Releases](../../releases). "Source code" is for people who want to build the app.
2. Open the file and follow the steps. You do not need administrator rights.

The installer is not signed, so Windows may show "Windows protected your PC". If you downloaded the file from the Releases of this page, choose "More info" and then "Run anyway".

To update, install the new version over the old one. To uninstall, use Windows Settings. In both cases your scores, projects, videos, templates and added images are kept.

## Getting started

![The editing window in English and dark mode. White notes on a navy background above a keyboard with golden light, with the settings on the right and the timeline below](assets/english.webp)

1. The settings open on the first start. Check where MuseScore Studio is. To open .msczchan files, choose the MuseChan program too. If FFmpeg is not found, press "Install".
2. Drop a score or a MIDI file in the middle of the window, or click there to choose one.
3. Choose a template at the top right. Play the video with the space bar and adjust what you like in the tabs below the template. The first five are for the picture during the music, the next three for the words on it (title, end card and song info), and the last two for the audio and the export.
4. Open "Export" at the top right and choose a [video](#video), a [Shorts video](#shorts-video), a [thumbnail](#thumbnail) or a [title and description](#title-and-description).

"Settings" switches between English and Japanese, and between light and dark mode.

"Save" writes your edits to a .svchan file. It holds only the edits, so keep the score, replaced audio, chosen MIDI file and thumbnail character where they are.

### Opening a MIDI file

![The editing window with only a MIDI file open. Golden bars fall on an indigo background. The Visualizer tab at the right sets the kind, colour, travel time and width, and the timeline shows the marks A, B and C](assets/visualizer-editor.webp)

A .mid or .midi file opens with a [visualizer](#visualizer) in place of the score. It begins with the template "Golden bars", and the audio is made with the standard sounds of MuseScore Studio. If you have audio from your DAW, you can [use it instead](#replacing-the-audio).

Markers in the MIDI file work like rehearsal marks. They appear in the timeline, in the export range, in the [song info](#song-info) and as time stamps in the description. Drums are heard but not shown, because they are not notes of a keyboard.

If you drop a MIDI file while a score is open, it moves the [keys below the score](#piano). To make a video of the MIDI file alone, choose it with "Open" at the top right.

## Changing the look

### Templates

![Previews of 12 video templates, eight pale ones with black notes and four dark ones with white notes](assets/templates.webp)

A template sets the background, keyboard, transition, title, end card, margin and more at once. Press the button at the top right to open a list with previews. Point at a template to read what kind of music it suits. To close the list without choosing, press the "×" at its top right or the Esc key.

| | Groups |
|---|---|
| Light backgrounds | Simple 6, Pale colours 12, Scenes 12, Seasons 12, Moods 18, Lines and space 10, Light and air 8, Everyday 8 |
| Dark backgrounds | Dark colours 12, Dark mode 12, Night scenes 12, Stage and lamps 12, Deep colours 10 |
| Both | Scrolling 8, Notes appear 4, Visualizer 16 |

<details>
<summary>Show all 172 video templates</summary>

![Previews of the 172 video templates in 16 groups](assets/templates-all.webp)

</details>

The six templates in "Simple" show only the score. The other 166 add a keyboard with soft light. All but "Standard" also add an end card. Choosing a video template also changes the thumbnail to the one of the same name and the Shorts video to a layout that suits it. A thumbnail or Shorts video that you have adjusted yourself stays as it is.

The "…" menu next to the template holds the rest:

- "Save current" adds your own settings to the list. Splits, the places where the template changes, keyframes, replaced audio, the export range, the words of the title and the end card, the length and frames of the end card, and your name and icon are not saved in a template.
- "Export current" writes a .svtemplate file for another person or PC. The images it uses are included, so check that you may share them. "Import template" reads such a file.
- "All defaults" takes the settings back to their defaults.

A small dot next to a setting means that it differs from the default. Right-click the setting to take back its default or the value of the template. "Undo" (Ctrl+Z) reverses any of these.

### More than one template in a piece

![A video of the score and the keyboard whose background and light change from pale blue to apricot and lavender as the music goes on](assets/template-change.gif)

When the mood of the music changes, divide the piece and give every part a template of its own. The upper row of the timeline shows the names of the templates. Right-click it, or press the button with two squares next to the template at the top right.

| To do this | Choose |
|---|---|
| Change everything from a measure on | "Another template from measure 51 on…" |
| Only divide, at a measure or at the current time | "Divide at measure 51", "Divide at the current time" |
| Divide at every rehearsal mark | "Divide at every rehearsal mark" |
| Change a range of measures, of time or of a rehearsal mark | "Choose a range…" |
| Remove a division | "Merge with … before it", "Merge with … behind it", "Merge all" |

The tabs "Score", "Background", "Piano", "Visualizer" and "Transition" belong to the part at the current time, and a line below the template tells which one that is. The title, the end card, the song info, the audio, the export settings and a chosen MIDI file belong to the whole piece.

Hold Ctrl and drag a border to move it. A part has to last 0.5 seconds or more. "Into this template" in the "Transition" tab sets how a part comes in. Until you change it, the transition of that part is used for at least 0.9 seconds.

### Screens and timeline

"View" in the "Score" tab is "One screen after another" at first. Screens usually show two systems, or one where the music is tall. "Systems" allows up to four. To split by systems alone, turn off "Rehearsal marks start a screen".

The numbers in the timeline are the measures at which the screens start. Choose a screen and use the icons above the timeline to split it, join it with the next one, or go back to automatic. To move a change in time, hold Ctrl and drag the border. It snaps to the start of a measure unless you also hold Alt.

### Scrolling

![A score that moves from right to left on an off-white background. Only the notes that sound are blue, and they turn black again. The coming notes and the staves are faint, and both ends fade into the background. The keyboard below lights up with the notes](assets/scroll.gif)

Choose "Scroll (follow the notes)" in "View" to let a score of one single line run by with the music. Notes appear when they sound, together with their ties and marks.

For this, the score is laid out again without its line and page breaks. Lines such as 8va and rit. are not cut at the end of a system and do not start again in brackets. This happens in a copy inside the app, and your score stays as it is. If a score cannot be laid out like this, the printed systems are joined side by side.

- "Position" is where the notes sound, counted from the left of the picture.
- "Notes ahead" shows the coming notes faintly. At 0 they are hidden.
- "Notes behind" fades the notes a few seconds after they sounded, which leads the eye to the current ones.
- "Note tint" is how strongly the notes take the colour of the light when they sound. At 0 they stay black or white. "Light" on the "Piano" tab changes the colour.
- "Glow" is the light around the notes that have just sounded.
- "Staves" sets how clear the staves and bar lines are.
- "Edges" is the width over which the score fades out at both sides.

The eight templates in "Scrolling" are made for this view. Their backgrounds have little colour, so that the notes and keys that sound stand out. It has no single screens, so "Systems" and splits do not apply.

### Notes that appear

![Two systems on a white background. At first there are only the staves, and the notes appear from left to right as they sound. The newest ones are golden, like the lit keys below](assets/note-by-note.gif)

"Screens, notes appear" in "View" keeps the screens of "One screen after another" and lets the notes appear as they sound. Nothing moves, so two systems and the keyboard stay in view. "Notes ahead", "Note tint" and the other settings work as in the scrolling view. The four templates in "Notes appear" use it.

### Zoom and position

![The score enlarged to 140% on a pink background, with a diamond for the keyframe in the lower row of the timeline](assets/keyframe.webp)

Choose the whole piece or the current screen in "Apply to" and change "Zoom". Drag the score to move it. To zoom in during the piece, press "Add keyframe" where the move should start, then change the size or position. It lasts until the next screen. The keyframes are the diamonds in the lower row of the timeline: click one to change it, drag it to move it, right-click it to delete it. The preview follows while you drag. Keyframes stick to the start of a measure and to rehearsal marks; hold Alt to place them freely.

### Background

![The same score on 12 backgrounds, eight pale ones and four dark ones](assets/backgrounds.webp)

The default is white paper. You can choose one of 196 gradients (118 light, 78 dark) or [your own image](#adding-your-own-images). The notes turn black or white to suit the background. If they are hard to read, lower "Strength" or raise "Blur".

<details>
<summary>Show all 196 backgrounds</summary>

![Previews of the 196 backgrounds, sorted into light and dark](assets/backgrounds-all.webp)

</details>

### Following dynamics, keys and sound

![Two screens of one piece. At mp the background is a little darker and the light is low. At ff the background is bright and the beams are tall](assets/effects.webp)

| Tab | Setting | What it does |
|---|---|---|
| Background | Dynamics change the light | Darker at p, brighter at f |
| Background | Keys change the colour | The colour shifts when the piece changes key. Keys close on the circle of fifths have similar colours |
| Background | The sound moves the light | Low and loud notes make it brighter, and it slowly returns. "Sway" sets how much |
| Piano | Velocity sets the height | Louder notes give taller beams and sparks |
| Piano | Velocity sets the brightness | Louder notes give brighter light |
| Piano | Keys change the colour of the light | The light shifts when the piece changes key |

All of these are off in the "Standard" template. Other templates may turn on the ones that suit them.

### Piano

![A score on a lavender background above a keyboard that lights up in gold, with beams, sparks and smoke](assets/piano.gif)

"Show a keyboard" puts 88 keys below the score. Both hands have the same colour at first. "A colour for each hand" gives each its own.

![Two close-ups of the keyboard. The flat one on the left, and the solid one on the right with front edges, shadows of the black keys and blue light on the neighbouring keys](assets/keyboards.webp)

"Solid keys" gives the keys height and shadows, and the lit keys shine on their neighbours. "Light" starts as "Automatic", which stays close to the background. Templates use "Split complement (to the background)", a colour from across the background, which is gold on blue and violet. With different colours for the hands, each gets one of the two colours across. There are 17 fixed colours too. "Bar", "Beams", "Sparks" and "Smoke" each disappear at 0%.

The keys follow the MIDI made from the score. To use a MIDI file from your DAW instead, press "Choose MIDI" or drop the file on the window. Its start is aligned for you, and "Delay" corrects it. The audio does not change.

### Visualizer

![Twelve visualizers in motion above the keys: falling, outlined and rising bars, a piano roll, ripples, stars and beams, a constellation, fireworks, the circle of fifths, bars over water, cherry blossoms and ribbons](assets/visualizers.gif)

A visualizer shows the notes as shapes that move above the keys. Choose one under "Kind" in the "Visualizer" tab. The previews move when you point at them.

| Group | Kinds |
|---|---|
| Bars | Falling bars, Glowing bars, Outlined bars, Rising bars, Piano roll, Bars over water |
| Light and shapes | Ripples, Stars and beams, Constellation, Fireworks, Circle of fifths, Cherry blossoms, Ribbons |

![Close-up of the five surfaces in motion, from left to right: satin, light, glass, metal and water colour. Light runs up a bar and sparks fly where it meets the keys](assets/surfaces.gif)

For bars, "Surface" decides what they look to be made of.

| Surface | Look |
|---|---|
| Automatic | One of the five below, to suit the kind and the background |
| Satin | Smooth, with a thin line of gloss |
| Light | Light flows inside, around a core that is almost white |
| Glass | The background shows through and is bent at the edges |
| Metal | Finely brushed, with reflections that glide along |
| Water colour | Like paint on paper, darker at its edges and a little uneven |

"Texture" and "Gloss" set how clearly the surface shows. At 0% of "Texture" the bars are plain. "Sparks" sets how many fly where a bar meets the keys.

![The score in the upper half and golden bars that fall onto the keys in the lower half](assets/score-visualizer.gif)

With a score, "Place" decides where it goes. "Below the score" divides the picture, and "Height" sets how. "Behind the score" keeps it faint, so that the notes stay readable. "Instead of the score" gives it the whole picture.

A shorter "Travel time" makes the bars faster and longer. More "Transparency" makes the shapes fainter and shows the background behind them. "Width", "Corners", "Glow", "Sparks" and "Guide lines" change the look further. The colours are shared with the "Piano" tab.

### Transitions

![Nine transitions in motion, each changing from one part of a score to the next](assets/transition.gif)

| Group | How the screen changes |
|---|---|
| Basic | "Cut" changes at once, "Fade" (the default) blends the screens |
| On the move | 10 ways in which the screens themselves move |
| Textures, Directions, Shapes, Parts | 36 patterns that reveal the next screen, such as Brush, Petals, Staff and Blinds |

- "Length" is the time the change takes.
- "Pace" is how the speed changes. "Lively" gathers itself, rushes and settles slowly. "Gentle" starts and stops softly. "Steady" keeps one speed.
- "Sheets" sends one or two plain sheets in a colour close to the background ahead of the next screen. It works with the patterns and with your own images.
- "Invert" turns the direction around.

In the [scrolling view](#scrolling) nothing changes during the piece, so the transition is used only next to the title and the end card.

### Title

![Nine title designs in motion on pale backgrounds, each with the name of the piece and an icon](assets/titles.gif)

In the "Title" tab, "Design" offers 40 animated designs. Point at one to see it move with the name of your piece. "As in the score" shows the title as it is printed on the first page.

The title, subtitle and credits are filled in from the score and can be changed. Under "Maker" you can add your name and an icon, which are also used for the next score you open. Set "Duration" to 0 to leave out the title.

### End card

![Nine end cards in motion on pale backgrounds, each with words of thanks, a frame for a video and an icon](assets/endcards.gif)

An end card follows the music with words such as "Thank you for watching" and frames for the videos you recommend. "Design" in the "End card" tab offers 33 animated designs. Choose "None" to end the video with the music.

![The End card tab. A white card shows words of thanks and an icon at the left and a frame for a video at the right](assets/ending.webp)

You can change all the words. They are also used for the next score you open, as are the length and the number of frames. The name and icon are those under "Maker" in the "Title" tab.

The frames are empty places. After the upload, open "End screen" in YouTube and lay your videos over the frames and the subscribe button over the circle. [An end screen needs a video of at least 25 seconds and can cover its last 5 to 20 seconds](https://support.google.com/youtube/answer/6388789?hl=en). The end card lasts 10 seconds unless you change "Duration". It has no sound. Shorts videos have [end cards of their own](#end-card-for-shorts).

### Song info

![Six designs for the song info: Plain, Card, Ring, Edge line, Sections and Label](assets/info.webp)

This shows the title and the progress in a corner while the music plays. It is off at first. Choose a "Design" in the "Song info" tab to use it.

![The Song info tab. A card at the upper left of a lavender picture shows the title, the composer, the mark C, a progress bar and the time](assets/info-editor.webp)

It can show the title, the rehearsal mark, a progress bar, the time and the measure, in any of the four corners. The score leaves room for it. The title comes from the "Title" tab, and the names of the rehearsal marks are those you enter in [Title and description](#title-and-description). If you rename "A" to "Chorus" there, the video says "Chorus" too. When you export a part, the progress counts within that part.

### Replacing the audio

In the "Audio" tab, press "Replace" and choose a WAV, FLAC, MP3 or similar file. The app compares its loudness with the audio made from the score and aligns the two. Change "Start" if it is still off.

If the tempo is not that of the score, or changes on the way, "Follow its tempo" is checked for you. The app finds every measure in the audio, and the screens, the notes and the keys follow it. The audio itself stays as it is. Without the check mark, only the start is aligned.

Long rests and passages that hardly change give few clues, so a small offset may remain there. Play the video to check it. If the audio does not match the score at all, for example because of other repeats, the app tells you.

## Exporting

### Video

![The Video tab with the resolution, frame rate, compression, range and folder, and a note that the range ends while notes are still sounding. Measures 43 to 56 are chosen, and the rest of the timeline is dimmed](assets/export.webp)

Videos are 16:9 MP4 files. The "Video" tab holds the settings, so you can see the preview while you choose.

| Setting | Choices |
|---|---|
| Resolution | Full HD (1920×1080) or 4K (3840×2160). 4K keeps lines and letters crisp, takes about three times as long and gives a larger file |
| Frame rate | 30 or 60 fps. 60 fps looks smoother and takes about twice as long |
| Compression | CPU or graphics card. Where the graphics card cannot do this, the CPU takes over by itself |

Drawing the pictures takes as long as before with a graphics card. In a test with a video of 8 seconds, the export became about a tenth shorter in 4K and hardly changed in Full HD.

For the range, drag the round handles of the bar, or enter measures or times. "Choose a section" lists the title, the end card and the sections between rehearsal marks, even marks that are hidden in the score. The title and the end card are named below the bar, in a stronger colour when the range includes them. A range of measures includes neither.

Press "Export video" to start. The progress appears at the bottom right. You can work on the thumbnail, the title and the description in the meantime, and export a video and a Shorts video at once.

Below the settings, and again before the export starts, the app lists what may be wrong: notes that are cut off at the ends of the range, audio that ends too early or starts late, song info that covers the score, a score that leaves the picture or is hidden by the keys, and a background picture that is too small. Press one with a time to see that place. You can export all the same.

Files go to the folder of the score at first. To use another one every time, set "Folder for exports" in "Settings".

### Shorts video

![The Shorts window. The usual video sits in the middle of a pale blue picture, with the title above and the composer below](assets/shorts.webp)

Shorts videos are 1080×1920, or 2160×3840 in 4K. The usual video sits in the middle, with the title and a subtitle around it. Drag the words and the video in the preview to move them.

![Previews of six Shorts templates with different fonts, frames and decorations](assets/shorts-templates.webp)

27 templates set the fonts, the places of the words, the frame and the decoration. The colours follow from the background of the video.

<details>
<summary>Show all 27 Shorts templates</summary>

![Previews of the 27 Shorts templates: the standard one, 8 with serifs, 8 with sans serifs, 6 with rounded letters and 4 with a visualizer in full height](assets/shorts-templates-all.webp)

</details>

Under "Background", "Kind" chooses what lies behind the video: an enlarged and blurred copy of it, or only its background without the notes and the keys.

[YouTube treats square or vertical videos of up to three minutes as Shorts](https://support.google.com/youtube/answer/15424877?hl=en). Choose a section of a longer piece in "Part to export". An end card for the Short appears at the right of the bar, because it always follows the part you chose.

"Lively parts" offers up to three parts of 15 to 60 seconds, found by how many notes there are, how loud they are, and the rehearsal marks. The best one is at the left. Point at one to see why it was chosen.

#### Visualizer in full height

![Four Shorts in motion. Below the title and a narrow strip of the score, golden and blue bars, bars over water and cherry blossoms move through the whole picture down to the keys](assets/shorts-tall.gif)

Choose "Visualizer in full height" as the "Kind" of the "Background". The notes then move through the whole picture, and the keyboard shows only the range of the exported part, with larger keys. The look follows the "Visualizer" and "Piano" tabs of the editing window. Uncheck "With the score" to leave out the strip. Four templates use this layout: "Cascade", "Skyline", "Keys only" and "Round strip".

### End card for Shorts

![Ten end cards for Shorts in motion. The words "本編はこちら" (watch the full video) and the thumbnail appear, and an arrow grows towards the lower left](assets/shorts-endcards.gif)

This card closes a Shorts video with words such as "Watch the full video" and the thumbnail of the full video. There are 14 designs, and every Shorts template but "Standard" comes with one. Choose "None" under "Design" to leave it out. The card has no sound and lasts 4 seconds unless you change "Duration" (2 to 10 seconds).

The arrow points at the lower left, where YouTube shows the link. The link is not part of the file, so add it after the upload: open the Shorts video under "Content" in YouTube Studio and choose the full video as "Related video". [YouTube Help](https://support.google.com/youtube/answer/14075157?hl=en) explains who can use this.

### Thumbnail

![The thumbnail window with a stained glass background, slanted notes, a character and the title at the bottom left](assets/thumbnail.webp)

Thumbnails are 1280×720. The four systems with the most notes and accidentals are laid out at a slant behind the title. For a MIDI file, the bars of a visualizer take the place of the score. There are 152 templates with the same names as those for videos, 209 backgrounds and 15 included fonts for Japanese and Latin text.

![Previews of 12 thumbnail templates](assets/thumbnail-templates.webp)

Drag the words and the character in the preview, or drag the right corners of a frame to change its size. For the character, use a PNG with a transparent background.

### Title and description

![The window for the title and the description. The form of the title, the names and the chapters are on the left, the finished title and description on the right](assets/caption.webp)

This makes the title and the description for YouTube and elsewhere. Press "Copy" next to each and paste it into the upload page.

The title is put together from the name of the piece, the composer and the kind of video. "Form" offers seven ways to arrange them, shown with your own piece, and "Kind" is a word such as "Piano score" that is kept for the next piece. You can also edit the finished title. The app tells you when it is longer than the 100 characters that YouTube takes.

The title, authors, key, tempo and time signature in the description come from the score, and the time stamps from its rehearsal marks. Rename the marks to something like "Verse" or "Chorus".

[YouTube shows chapters when there are at least three time stamps, the first is 0:00 and each chapter lasts at least 10 seconds](https://support.google.com/youtube/answer/9884579?hl=en). Shorter sections are joined with the one before. An end card of 10 seconds or more becomes a chapter of its own.

## Animations in the app

Tabs, buttons, lists and the preview move briefly when you use them. To stop this, turn off "Animation effects" in the Windows settings under "Accessibility" > "Visual effects". Your videos are not affected.

## Keyboard shortcuts

| Key | Action |
|---|---|
| Space | Play or stop |
| ← / → | Previous or next screen |
| Shift+← / → | Previous or next measure |
| Ctrl+← / → | Move by one frame |
| Ctrl++ / Ctrl+- | Zoom the timeline in or out |
| F11 | Full screen preview |
| Ctrl+Z / Ctrl+Y | Undo or redo |
| Ctrl+O / Ctrl+S | Open or save |
| Ctrl+E | Open "Export" |

## Adding your own images

You can add PNG and JPEG files as transitions and backgrounds. Press "Add" below the list. The app keeps a copy, so you may move the original afterwards.

For a transition, use a greyscale image. The next screen appears first where the image is black and last where it is white. A gradient from black on the left to white on the right changes from left to right. Use a 16:9 image to avoid distortion.

To continue a project on another PC, add images of the same names there before you open it.

## Troubleshooting

**A score does not open and the message ends with "(measure coordinates)".** Update ScoreVideoChan with the [latest installer](../../releases/latest). Up to 0.4.0 it could not open scores with MuseScore Studio 4.6 or earlier.

**The sound differs from MuseScore Studio.** The app makes the audio with the standard sounds of MuseScore Studio (MuseScore Basic) and without VST effects at first. To use the sounds set in the score, choose "Sounds of the score (standard sounds if they fail)" under "Sounds for the score" in "Settings" and open the score again. A score that failed once opens with the standard sounds from then on. After you have fixed its sounds, choose "Only the sounds of the score" to try them again. With this choice, a score does not open if its sounds fail.

**The video has another name.** If another program has the old video open, the new one gets a name like "Title (2).mp4". A failed or cancelled export leaves the old video as it was.

**The template is shown as changed in an older project.** Templates have new colours and end cards in some versions, while your project keeps its own settings. Choose the template again to get the new look.

**Notes do not appear one by one.** The scrolling view and the screens on which notes appear need the places of the notes. If these cannot be read from the score, it moves evenly through each measure. The "Score" tab tells you when this happens.

**There are no chapters in the description.** Add rehearsal marks in MuseScore Studio, save the score and open it again. They can be hidden if you do not want to print them.

## Building

You need the C++ desktop tools of Visual Studio 2022, CMake 3.22 or later, Qt 6.8 for MSVC 2022 x64 (with Qt SVG, Qt Multimedia and windeployqt) and PowerShell 7. Run this in the root of the project, with the path of your own Qt:

```powershell
./build.ps1 -QtDir 'C:/Qt/6.8.3/msvc2022_64' -Package
```

When the build and the tests succeed, you find `out/app/ScoreVideoChan.exe`. It needs the other files in that folder. To make the installer, install [Inno Setup 6](https://jrsoftware.org/isdl.php) and use `-Installer` in place of `-Package`.

## License

ScoreVideoChan is released under the [GNU General Public License v3.0](LICENSE), including the transition images and the built-in backgrounds.

- The licenses of Qt, the 15 fonts and other included parts are in [installer/THIRD-PARTY.txt](installer/THIRD-PARTY.txt).
- The piece in the pictures is "Hacking to the Gate" by Chiyomaru Shikura. The rights to the music and the character belong to their owners. The pictures are not covered by the GPL.
