# ScoreVideoChan

[日本語](README.md) | English

![ScoreVideoChan banner. On the left, the name and a character with indigo hair holding a clapperboard. On the right, the editing window with a score, a keyboard, settings and a timeline](assets/banner.png)

**A Windows app that makes a video that moves with the music: open a score or a MIDI file and choose a template.**

**[Download](../../releases)** | [Getting started](#getting-started) | [Find what you want to do](#find-what-you-want-to-do) | [Troubleshooting](#troubleshooting)

The app is available in English and Japanese. Most pictures below show the Japanese interface.

## Features

![Golden bars fall through an indigo night onto a keyboard. The keys light up and sparks rise where the bars land. A card at the upper left shows the title, the rehearsal mark and a progress bar](assets/visualizer.gif)

| The score runs by | The keys light up |
|---|---|
| ![A score that moves from right to left on an off-white background. Only the notes that sound are blue](assets/scroll.gif) | ![Two systems of a score on a lavender background. The keyboard below lights up in gold with the music, with beams, sparks and smoke](assets/piano.gif) |
| **Score and bars together** | **The mood changes on the way** |
| ![The score in the upper half and golden bars that fall onto the keys in the lower half](assets/score-visualizer.gif) | ![A video of the score and the keyboard whose background and light change from pale blue to apricot and lavender as the music goes on](assets/template-change.gif) |

- Opens scores from [MuseScore Studio](https://musescore.org/) (.mscz, .mscx) as they are.
- Works with **only a MIDI file**, which holds the pitch and length of each note.
- Sets the whole look with one of **172 templates**.
- Changes the screens for you at the sections of the piece.
- Turns notes into moving shapes with **13 visualizers**.
- Takes your own audio and matches the start and the tempo.
- Also makes Shorts videos, thumbnails, titles and descriptions from the same piece.
- Exports in Full HD or 4K.

Your scores and videos are never uploaded. The app goes online only to check for updates and to download FFmpeg.

## Find what you want to do

| I want to | Go to |
|---|---|
| Just make a video | [Getting started](#getting-started) |
| Change the whole look | [Templates](#templates) |
| Let the score run sideways | [Ways to show the score](#ways-to-show-the-score) |
| Let notes fall from above | [Visualizer](#visualizer) |
| Use my own picture as the background | [Background](#background) |
| Show the title or the progress | [Song info](#song-info) |
| Use my own audio | [Replacing the audio](#replacing-the-audio) |
| Use only a MIDI file | [Only a MIDI file](#only-a-midi-file) |
| Export only the chorus | [Video](#video) |
| Make a Shorts video | [Shorts video](#shorts-video) |
| Make a thumbnail | [Thumbnail](#thumbnail) |
| Undo my settings | [Back to the defaults](#back-to-the-defaults) |

## Getting started

### 1. What you need

| You need | For |
|---|---|
| Windows 11 x64 | Running the app |
| [MuseScore Studio 4](https://musescore.org/en/download) | Reading scores and making the audio. MIDI files need it too |
| [FFmpeg](https://ffmpeg.org/download.html#build-windows) | Exporting videos and replacing the audio. The app can install it for you |

- To open .msczchan files you also need [MuseChan](https://github.com/MqcCheeze/MuseChan).
- MuseChan is a fork of MuseScore Studio.

### 2. Install

1. Download `ScoreVideoChan-(version)-Setup.exe` from [Releases](../../releases).
2. Open the file and follow the steps.

- You do not need administrator rights.
- If "Windows protected your PC" appears, choose "More info" and then "Run anyway".
- Windows shows this because the installer has no signature that proves who made it.
- Do this only with a file from the Releases of this page.

<details>
<summary>Updating and uninstalling</summary>

- To update, install the new version over the old one.
- To uninstall, use Windows Settings.
- Both keep your scores, edits, videos, templates and added images.

</details>

### 3. First settings

<img src="assets/setup.webp" width="560" alt="The settings in Japanese. Below the appearance, the language, the sounds for the score and the folder for exports are the places of MuseScore Studio, MuseChan and FFmpeg. An Install button is next to the note about FFmpeg">

- This window opens on the first start.
- Choose "English" in the second row, "言語 / Language", if you like.
- Check that the place of MuseScore Studio is filled in.
- If FFmpeg is not found, press "Install".
- The download of FFmpeg is about 115 MB.

### 4. Make a video

![A recording of the steps. A score is dropped on the window and opens. The template "Lavender" is chosen from the list and the look changes. After playing it, "Video" is chosen in the "Export" menu](assets/start-en.gif)

1. Drop a score or a MIDI file in the middle of the window.
2. Choose a look under "Template" at the top right.
3. Press the space bar to play it.
4. Open "Export" at the top right and choose what to make.

## The window

![The editing window. At the left, a preview with two systems and a keyboard on a pale blue background. At the right, the template, ten tabs in a column and the settings. At the bottom, the timeline with the name of the template, the title, the measure numbers and the end card](assets/layout.webp)

| Place | What is there |
|---|---|
| Left | The preview. It shows every change at once |
| Top right | The template and "Export" |
| Right | The tabs with the settings. The table below explains them |
| Bottom | The timeline. The numbers are the measures at which the screens start |

| Tabs | What they set |
|---|---|
| Score, Background, Piano, Visualizer (shapes that move with the sound), Transition (how one screen gives way to the next) | The picture while the music plays |
| Title, End card, Song info | The words in the video |
| Audio, Video | The sound, the quality and the part to export |

- F11 shows the preview in full screen, and Esc brings you back.
- "Save" lets you go on with your edits later.
- The .svchan file it writes holds only the edits.
- Keep your score and audio files where they are.

## Changing the look

### Templates

![Previews of 12 video templates, eight pale ones with black notes and four dark ones with white notes](assets/templates.webp)

- A template changes the background, the keyboard, the title and more at once.
- Press "Template" at the top right to see the previews.
- Point at a preview to read what kind of music it suits.
- The thumbnail and the Shorts video change to match.
- You can turn off the keyboard or the end card afterwards.

![The list of templates in Japanese. Previews stand in groups, the chosen one has a frame, and a line at the bottom says what kind of music it suits](assets/template-list.webp)

<details>
<summary>Show all 172 templates</summary>

| | Groups |
|---|---|
| Light backgrounds | Simple 6, Pale colours 12, Scenes 12, Seasons 12, Moods 18, Lines and space 10, Light and air 8, Everyday 8 |
| Dark backgrounds | Dark colours 12, Dark mode 12, Night scenes 12, Stage and lamps 12, Deep colours 10 |
| Both | Scrolling 8, Notes appear 4, Visualizer 16 |

![Previews of the 172 video templates in 16 groups](assets/templates-all.webp)

</details>

<details>
<summary>What comes with a template</summary>

- All but the six templates in "Simple" add a keyboard.
- All but "Standard" add an end card.
- A thumbnail or Shorts video that you have adjusted yourself stays as it is when you change the template.

</details>

### More than one template in a piece

![The editing window with a template of its own for each of three parts. The upper row of the timeline shows pale blue, apricot and lavender, and the right-click menu has entries to divide, choose a range and merge](assets/acts.webp)

1. Right-click the upper row of the timeline where the look should change.
2. Choose how to divide from the menu.
3. Choose a template for the new part.

Rehearsal marks are the letters such as A and B that mark the sections of a score.

| I want to | Choose |
|---|---|
| Change everything from a measure on | "Another template from measure 51 on…" |
| Only divide | "Divide at measure 51", "Divide at the current time" |
| Divide at every rehearsal mark | "Divide at every rehearsal mark" |
| Change only a part | "Choose a range…" |
| Remove a division | "Merge with … before it", "Merge all" |

- Hold Ctrl and drag a border to move it.

<details>
<summary>Rules for the parts</summary>

- The five tabs from "Score" to "Transition" belong to each part.
- The title, the end card, the song info, the audio and the export settings belong to the whole piece.
- The tabs show the settings of the part at the current time.
- A part has to last 0.5 seconds or more.
- "Into this template" in the "Transition" tab sets how a part comes in.

</details>

### Ways to show the score

![The same piece in three views. At the left, two systems change screen by screen. In the middle, one line of music runs by. At the right, the staves stand still and the notes appear as they sound](assets/score-modes.gif)

Choose one under "View" in the "Score" tab.

| View | What moves |
|---|---|
| One screen after another | Shows one or two systems at a time (the default) |
| Scroll (follow the notes) | One line of music runs by |
| Screens, notes appear | The screen stands still and the notes appear as they sound |

#### Splitting and joining screens

![A recording of the editing window. The split button turns a screen of two systems into two screens of one. The join button puts them together again](assets/split.gif)

- The app chooses the screens when you open a score.
- To change them, press "Split" or "Join next" above the timeline.
- "Back to automatic" undoes this.
- Hold Ctrl and drag a border to change the time.

<details>
<summary>Number of systems and place of the borders</summary>

- Screens usually show two systems, or one where the music is tall.
- "Systems" allows up to four.
- A rehearsal mark starts a new screen.
- A border snaps to the start of a measure when you drag it close.
- Hold Alt as well to place them freely.

</details>

#### Scrolling and notes that appear

![Two systems on a white background. At first there are only the staves, and the notes appear from left to right as they sound. The newest ones are golden, like the lit keys below](assets/note-by-note.gif)

| Setting | What it changes |
|---|---|
| Notes ahead | How clear the coming notes are. 0 hides them |
| Notes behind | How clear the notes stay after they sounded |
| Note tint | How strongly the sounding notes are coloured |
| Glow | The light around the notes that just sounded |
| Staves | How clear the staves and bar lines are |
| Position | Where the notes sound, from left to right (scrolling only) |
| Edges | How wide the score fades at both sides (scrolling only) |

- For scrolling, the score is laid out again without line breaks.
- This happens in a copy inside the app, so your score stays as it is.

### Zoom and position

![A score on a pink background is enlarged smoothly during the piece, until the upper of two systems fills the picture](assets/zoom.gif)

A keyframe is a mark that says "move here".

1. Press "Add keyframe" where the move should start.
2. Change "Zoom".
3. Drag the score into place.

- The next screen starts at the usual size again.
- To use one size for the whole piece, choose "Whole piece" in "Apply to".

<details>
<summary>Changing a keyframe</summary>

![The score enlarged to 140% on a pink background, with a diamond for the keyframe in the lower row of the timeline](assets/keyframe.webp)

- Keyframes are the diamonds in the lower row of the timeline.
- Click one to change its size and position.
- Drag it to change its time.
- Right-click it to delete it.
- A keyframe snaps to the start of a measure or a rehearsal mark when you drag it close.
- Hold Alt to place them freely.

</details>

### Background

![The same score on 12 backgrounds, eight pale ones and four dark ones](assets/backgrounds.webp)

- The default is white paper.
- There are 196 gradients.
- You can use [your own image](#adding-your-own-images) too.
- The notes turn black or white to suit the background.
- If the notes are hard to read, lower "Strength" or raise "Blur".

<details>
<summary>Show all 196 backgrounds</summary>

![Previews of the 196 backgrounds, sorted into light and dark](assets/backgrounds-all.webp)

</details>

#### An image on top

![Four samples with a picture of the moon or a pattern of flowers over the background: normal, in the colours below, soft light, and tiles with multiply](assets/overlay.webp)

1. Press "Add" under "Image on top" in the "Background" tab.
2. Choose how it mixes under "Blending".
3. Set how clear it is with "Opacity".

| Blending | Good for |
|---|---|
| Normal | Keeping the colours of the image |
| In the colours below | Photographs. The colours stay in harmony |
| Soft light, Overlay | Adding only a little light and shade |
| Multiply, Darken | Drawings and the texture of paper. Multiply lets white disappear |
| Screen, Lighten | Lights and stars. Screen lets black disappear |
| Colour | Changing the colours and keeping light and shade |

- "Fit" fills the picture, shows all of the image or repeats it as tiles.
- "Soft edges" lets the edges melt into the background.

#### Light and colour that follow the music

![Two screens of one piece. At mp the background is a little darker and the light is low. At ff the background is bright and the beams are tall](assets/effects.webp)

Velocity is the MIDI value for how loud each note is.

| Tab | Setting | What it does |
|---|---|---|
| Background | Dynamics change the light | Darker at p, brighter at f |
| Background | Keys change the colour | The colour shifts when the piece changes key |
| Background | The sound moves the light | Low and loud notes make it brighter |
| Piano | Velocity sets the height | Louder notes give taller light |
| Piano | Velocity sets the brightness | Louder notes give brighter light |
| Piano | Keys change the colour of the light | The light shifts when the piece changes key |

All of these are off in the "Standard" template.

### Piano

![Two close-ups of the keyboard. The flat one on the left, and the solid one on the right with front edges, shadows of the black keys and blue light on the neighbouring keys](assets/keyboards.webp)

- "Show a keyboard" puts 88 keys at the bottom.
- "Solid keys" gives them height and shadows.
- "A colour for each hand" gives the right and the left hand their own colours.
- "Light" offers colours that suit the background and 17 fixed ones.
- "Bar", "Beams", "Sparks" and "Smoke" disappear at 0%.

<details>
<summary>Moving the keys with your own MIDI file</summary>

- The keys follow the MIDI made from the score.
- To use a file from your DAW (music software), press "Choose MIDI".
- While a score is open, you can also drop the file on the window.
- Its start is aligned for you.
- If it is off, correct it with "Delay".
- The audio does not change.

</details>

### Visualizer

![Twelve visualizers in motion above the keys: falling, outlined and rising bars, a piano roll, ripples, stars and beams, a constellation, fireworks, the circle of fifths, bars over water, cherry blossoms and ribbons](assets/visualizers.gif)

- A visualizer turns the notes into moving shapes.
- Choose one of 13 under "Kind" in the "Visualizer" tab.

| Place | How it looks |
|---|---|
| Below the score | Divides the picture into two halves |
| Behind the score | Stays faint, so that the notes can be read |
| Instead of the score | Fills the whole picture |

#### Surface of the bars

![Close-up of the five surfaces in motion, from left to right: satin, light, glass, metal and water colour. Light runs up a bar and sparks fly where it meets the keys](assets/surfaces.gif)

- From left to right: Satin, Light, Glass, Metal and Water colour.
- "Automatic" picks one that suits the background.
- "Texture" and "Gloss" set how clearly it shows.

#### Falling speed

![Three videos with a falling speed of 50%, 100% and 200%. The larger the number, the longer and faster the bars](assets/speeds.gif)

- Choose from 25 to 400%.
- At 100%, a note crosses the picture in 3 seconds.
- It is called "Speed" where the notes run sideways.

#### Measure numbers, note names and where bars vanish

![Three samples: bars that vanish at a line above the keys, measure numbers with note names, and a piano roll that sounds at the left](assets/guides.webp)

| Setting | What it changes |
|---|---|
| Measure numbers | Numbers at the left end of the measure lines. Every measure, every 4 or every 5 |
| Note names | C D E, ドレミ or Do Re Mi on the bars |
| Vanish at | How high the bars sound and vanish. 0% is just above the keys |
| Fade length | How long they grow faint before they vanish |
| Sounds at | Where the notes sound, from left to right (piano roll and ribbons) |
| Line where it sounds | How clear that line is |
| Measure lines, Guide lines | How clear the lines of the measures and of the pitches are |

- Measure numbers and note names are off at first.
- For rising bars, the piano roll and ribbons, "Vanish at" is how far they get after they sounded.

### Transitions

![Nine transitions in motion, each changing from one part of a score to the next](assets/transition.gif)

- A transition is the way one screen changes to the next.
- Point at a preview in the list to see it move.
- "Try it" plays the next change.

| Setting | What it changes |
|---|---|
| Length | How long the change takes |
| Pace | How the speed changes: "Lively", "Gentle" or "Steady" |
| Sheets | How many coloured sheets pass ahead of the next screen |
| Invert | The direction |

<details>
<summary>Kinds and details</summary>

![The list of transitions. Cut and Fade under Basic, ten moving ones, and textures such as Brush, Ink and Water colour, each shown halfway through the change](assets/transitions.webp)

| Group | How the screen changes |
|---|---|
| Basic | "Cut" changes at once, "Fade" (the default) blends the screens |
| On the move | 10 ways in which the screens themselves move |
| Textures, Directions, Shapes, Parts | 36 patterns that reveal the next screen |

- The same transition is used at the start and the end of the video.
- Uncheck "Also at the very start" or "Also at the very end" to leave it out.
- With a scrolling score, it is used only next to the title and the end card.

</details>

## Adding words

### Title

![Nine title designs in motion on pale backgrounds, each with the name of the piece and an icon](assets/titles.gif)

- Choose one of 40 under "Design" in the "Title" tab.
- The title and the composer come from the score.
- You can change all the words.
- Add the name of your channel and an icon under "Maker".
- Set "Duration" to 0 to leave out the title.

<details>
<summary>The settings and details</summary>

![The Title tab. A white card on an apricot background shows a round icon next to the title, the subtitle, the credits and the name of the maker](assets/title.webp)

- Your name and icon are also used for the next score you open.
- Right-click a field to take back the words of the score.
- "As in the score" cuts out the title as it is printed.
- If the cut is off, adjust "Crop".

</details>

### End card

![Nine end cards in motion on pale backgrounds, each with words of thanks, a frame for a video and an icon](assets/endcards.gif)

- An end card is the picture after the music, with words of thanks and frames for other videos.
- Choose one of 33 under "Design" in the "End card" tab.
- It lasts 10 seconds unless you change "Duration".
- Choose "None" under "Design" to leave it out.

The frames hold no videos themselves. Lay them over in YouTube after the upload.

1. Open "End screen".
2. Lay the videos you recommend over the frames.
3. Lay the subscribe button over the circle.

<details>
<summary>The settings and details</summary>

![The End card tab. A white card shows words of thanks and an icon at the left and a frame for a video at the right](assets/ending.webp)

- There can be up to two frames.
- Uncheck "Subscribe button" to leave out the circle.
- Your words and the number of frames are also used for the next score.
- The end card has no sound.
- [An end screen needs a video of at least 25 seconds and can cover its last 5 to 20 seconds](https://support.google.com/youtube/answer/6388789?hl=en).

</details>

### Song info

![Six designs for the song info: Plain, Card, Ring, Edge line, Sections and Label](assets/info.webp)

- It shows the title or the progress in a corner while the music plays.
- It is off at first, so choose a "Design" in the "Song info" tab.
- Pick from the title, the rehearsal mark, the progress, the time and the measure.
- The score leaves room for it.

<details>
<summary>The settings and details</summary>

![The Song info tab. A card at the upper left of a lavender picture shows the title, the composer, the mark C, a progress bar and the time](assets/info-editor.webp)

- It can sit in any of the four corners.
- To show "Chorus" instead of "A", rename the chapter in [Title and description](#title-and-description).
- When you export a part, the progress counts within that part.

</details>

## Changing the sound

### Replacing the audio

<img src="assets/audio.webp" width="380" alt="The settings after choosing audio with another tempo. A note says that every measure was matched because the tempo is not that of the score, and the box Follow its tempo is checked">

1. Press "Replace" in the "Audio" tab.
2. Choose a WAV, FLAC, MP3 or similar file.
3. Play the video to check that it fits.

- The start is aligned for you.
- If the tempo is not that of the score, the picture follows the audio.
- The audio itself stays as it is.
- If it is still off, correct it with "Start".

<details>
<summary>How the tempo is matched</summary>

- "Follow its tempo" is checked when the app finds another tempo.
- Without the check mark, only the start is aligned.
- A small offset may remain at long rests and where little changes.
- The app tells you if the audio does not match, for example because it is another piece.

</details>

### Only a MIDI file

![The editing window with only a MIDI file open. Golden bars fall on an indigo background. The Visualizer tab at the right sets the kind, the falling speed, where the notes vanish, measure numbers and note names, and the timeline shows the marks A, B and C](assets/visualizer-editor.webp)

- A .mid or .midi file opens with a [visualizer](#visualizer) in place of the score.
- The audio is made with the standard sounds of MuseScore Studio.
- You can replace it with audio from your DAW (music software).
- Markers in the file work like rehearsal marks.
- Drums are heard but not shown.
- While a score is open, choose the MIDI file with "Open" at the top right.

## Exporting

![The open Export menu in Japanese, with the entries Video, Shorts video, Thumbnail, and Title and description](assets/menu.webp)

### Video

![A recording of choosing a range. The round handles of the bar in the Video tab are dragged, the preview shows each place, and measures 43 to 58 are chosen](assets/range.gif)

- This makes a 16:9 MP4 file.
- Set the quality and the range in the "Video" tab.
- Drag the handles to export only a part.
- "Choose a section" offers the sections between rehearsal marks.
- Press "Export video" to start.

| Setting | Choices |
|---|---|
| Resolution | Full HD (1920×1080) or 4K (3840×2160). 4K takes about three times as long |
| Frame rate (pictures per second) | 30 or 60 fps. 60 fps looks smoother and takes about twice as long |
| Compression | CPU or graphics card |

<details>
<summary>How the range is counted and how long it takes</summary>

- The handles snap to the start of a measure.
- Measure numbers are those printed in the score.
- A range of measures leaves out the title and the end card.
- If the graphics card cannot be used, the CPU takes over by itself.
- A graphics card does not change the time it takes to draw the pictures.
- In a test with a video of 8 seconds, 4K became about a tenth shorter and Full HD hardly changed.

</details>

#### Before you export

![The Video tab with the resolution, frame rate, compression, range and folder, and a note that the range ends while notes are still sounding. Measures 43 to 56 are chosen, and the rest of the timeline is dimmed](assets/export.webp)

The app tells you what may go wrong before it starts.

- Notes that are cut off
- Audio that ends too early or starts late
- Words that cover the score
- A score that leaves the picture or is hidden by the keys
- A background image that is too small and looks blurred

Press an entry with a time to see that place. You can export all the same.

#### Progress and folder

![The editing window while a video and a Shorts video are exported at once. Two small notices at the bottom right show the progress and a button to cancel](assets/progress.webp)

- The progress appears at the bottom right.
- A video and a Shorts video can be exported at once.
- You can edit the thumbnail and the description in the meantime.
- Files go to the folder of the score at first.
- To use another folder every time, set "Folder for exports" in "Settings".

### Shorts video

![The Shorts window. The usual video sits in the middle of a pale blue picture, with the title above and the composer below](assets/shorts.webp)

1. Choose "Shorts video" in "Export".
2. Choose the part to use in "Part to export".
3. Drag the words and the video into place.

- It is 1080×1920, or 2160×3840 in 4K.
- Not sure which part? "Lively parts" suggests up to three.
- [YouTube treats square or vertical videos of up to three minutes as Shorts](https://support.google.com/youtube/answer/15424877?hl=en).

![Previews of six Shorts templates with different fonts, frames and decorations](assets/shorts-templates.webp)

- There are 27 templates.
- The colours follow from the background of the video.
- "Kind" under "Background" chooses what lies behind the video.

<details>
<summary>Show all 27 templates</summary>

![Previews of the 27 Shorts templates: the standard one, 8 with serifs, 8 with sans serifs, 6 with rounded letters and 4 with a visualizer in full height](assets/shorts-templates-all.webp)

</details>

#### Visualizer in full height

![Four Shorts in motion. Below the title and a narrow strip of the score, golden and blue bars, bars over water and cherry blossoms move through the whole picture down to the keys](assets/shorts-tall.gif)

- The notes move through the whole height of the picture.
- Choose "Visualizer in full height" as the "Kind" of the "Background".
- The keyboard shows only the range that is used, with larger keys.
- The shapes and colours come from the "Visualizer" and "Piano" tabs of the editing window.
- Uncheck "With the score" to show only the notes.

#### End card for Shorts

![Ten end cards for Shorts in motion. The words "本編はこちら" (watch the full video) and the thumbnail appear, and an arrow grows towards the lower left](assets/shorts-endcards.gif)

- It closes the Short with "Watch the full video" and the thumbnail of that video.
- There are 14 designs.
- It lasts from 2 to 10 seconds.

Add the link to the full video after the upload.

1. Open the Shorts video under "Content" in YouTube Studio.
2. Choose the full video as "Related video".

[YouTube Help](https://support.google.com/youtube/answer/14075157?hl=en) explains who can use this.

### Thumbnail

![A recording of the thumbnail window. The character is dragged to the right and snaps to a guide. Then a corner of the title is dragged and the words grow](assets/thumbnail-drag.gif)

- This makes a picture of 1280×720.
- Drag the words and the character to move them.
- Drag a corner to change the size.
- The four systems with the most notes are chosen for the back.
- The title and the composer come from the score.

![The thumbnail window with a stained glass background, slanted notes, a character and the title at the bottom left](assets/thumbnail.webp)

- For the character, use a PNG with a transparent background.
- Its shadow falls away from the brightest part of the background.
- There are 15 fonts, chosen separately for Japanese and Latin text.

![Previews of 12 thumbnail templates](assets/thumbnail-templates.webp)

- There are 152 templates and 209 backgrounds.
- "Match the character" makes a background from the colours of the character.

<details>
<summary>Show all 152 templates</summary>

![Previews of the 152 thumbnail templates in the same 14 groups as the video templates](assets/thumbnail-templates-all.webp)

</details>

<details>
<summary>Show all 209 backgrounds</summary>

![Previews of the 209 thumbnail backgrounds with the same title: plain colours, patterns and pictures](assets/thumbnail-colors.webp)

</details>

### Title and description

![The window for the title and the description. The form of the title, the names and the chapters are on the left, the finished title and description on the right](assets/caption.webp)

- This writes the text for YouTube from your score.
- Press "Copy" and paste it into the upload page.
- "Form" offers seven ways to arrange the title.
- The description has the title, the authors, the key, the tempo and the time signature.
- Time stamps such as "0:15 Verse" come from the rehearsal marks.
- You can rename "A" to something like "Verse".

<details>
<summary>Length, usual text and chapters</summary>

- The app tells you when the title is longer than 100 characters.
- "Comment" is for words about this piece only.
- "Usual text" is for links and hashtags.
- The usual text is also used for the next piece.
- [YouTube shows chapters when there are at least three time stamps, the first is 0:00 and each chapter lasts at least 10 seconds](https://support.google.com/youtube/answer/9884579?hl=en).
- Sections under 10 seconds are joined with the one before or after.

</details>

## Handy extras

### Saving and sharing templates

<img src="assets/share.webp" width="280" alt="The menu of the button with three dots next to the template, in Japanese: Save current, Delete template, Export current, Import template, back to the values of the template, All defaults">

Press "…" next to the name of the template.

| I want to | Choose |
|---|---|
| Add my settings to the list | "Save current" |
| Give them to someone or to another PC | "Export current" |
| Use a template I was given | "Import template" |

- The file to share is a .svtemplate file.
- The images it uses are included.
- Check that you may share them first.
- To start every new score with a template, right-click it in the list and choose "Set as default".

<details>
<summary>What a template does not hold</summary>

- Splits and joined screens
- The places where the template changes
- Keyframes
- Replaced audio
- The export range
- The words of the title and the end card
- The length and the frames of the end card
- Your name and icon

</details>

### Back to the defaults

<img src="assets/reset.webp" width="420" alt="A right click on Beams in the Piano tab, in Japanese. It offers the default of 60% and the value of the template, 26%. Settings that differ from the default have a small dot">

- A small dot marks a setting that differs from the default.
- Right-click a setting to take it back.
- "All defaults" in "…" takes back everything.
- If that was too much, press Ctrl+Z.

### Adding your own images

| You can add | Where |
|---|---|
| A background for the score | The "Background" tab |
| An image on top of it | "Image on top" in the "Background" tab |
| A background for the thumbnail | "Background" in the thumbnail window |
| A transition | Below the list in "Transition" |

- Press "Add" and choose a PNG or JPEG file.
- The app keeps a copy, so you may move the original afterwards.
- To go on with a project on another PC, add images of the same names there.

<details>
<summary>Making an image for a transition</summary>

1. Draw a black and white image in a paint program.
2. Make the parts that change first black and those that change last white.
3. Choose it with "Add" and press "Try it".

- Black at the left and white at the right changes from left to right.
- 1920×1080 is large enough.
- The softer the step from black to white, the softer the edge.

</details>

### Keyboard shortcuts

| Key | Action |
|---|---|
| Space | Play or stop |
| ← / → | Previous or next screen |
| Shift+← / → | Previous or next measure |
| Ctrl+← / → | Move by one frame |
| Ctrl++ / Ctrl+- | Zoom the timeline in or out |
| F11 | Full screen |
| Ctrl+Z / Ctrl+Y | Undo or redo |
| Ctrl+O / Ctrl+S | Open or save |
| Ctrl+E | Open "Export" |

- Space, ← and →, F11, Ctrl+Z and Ctrl+Y also work in the Shorts window.
- While words are chosen there, ← and → move them.

### Dark mode, language and updates

![The editing window in English and dark mode. White notes on a navy background above a keyboard with golden light, with the settings on the right and the timeline below](assets/english.webp)

- Switch to dark mode or to Japanese in "Settings".
- From the second start on, the app checks for a new version each time.
- It does not send your scores or settings when it does this.
- An "Update" button appears when there is one.
- To stop this, uncheck "Check when the program starts" in "About this program".
- The app's own animations stop when you turn off "Animation effects" in Windows.

## Troubleshooting

<details>
<summary>A score does not open</summary>

- If the message ends with "(measure coordinates)", the app is out of date.
- Update it with the [latest installer](../../releases/latest).

</details>

<details>
<summary>The sound differs from my score</summary>

- At first, the app uses the standard sounds (MuseScore Basic).
- To use the sounds of the score, change "Sounds for the score" in "Settings".
- Open the score again afterwards.

| Choose | If the sounds of the score fail |
|---|---|
| Sounds of the score (standard sounds if they fail) | The standard sounds are used, also the next time |
| Only the sounds of the score | The score does not open. Use this to try again after fixing the sounds |

</details>

<details>
<summary>The video has another name</summary>

- A video that is open in another program cannot be replaced.
- The new one then gets a name like "Title (2).mp4".
- A cancelled export leaves the old video as it was.

</details>

<details>
<summary>I cannot press an entry in "Export"</summary>

- A video of that kind is being exported.
- Wait until it is done, or cancel it at the bottom right.

</details>

<details>
<summary>"(changed)" follows the name of the template</summary>

- A setting has changed since you chose the template.
- Projects from an older version may show this by themselves.
- Choose the template again to get the new look.

</details>

<details>
<summary>Notes do not appear in time with the sound</summary>

- This happens when the places of the notes cannot be read from the score.
- The "Score" tab tells you so.
- The app then moves evenly through each measure.

</details>

<details>
<summary>The words of a Shorts video cover the score</summary>

- Words that you moved by hand stay there when the video changes its size.
- Choose "Automatic" in "Position" under "Text position and fonts" to arrange them again.

</details>

<details>
<summary>There are no chapters in the description</summary>

- Chapters come from rehearsal marks.
- Add them in MuseScore Studio and save the score.
- Then open the score again.
- Hidden marks work too.

</details>

## Building

This is for people who want to build the app from its source. To use it, the [installer](../../releases) is enough.

<details>
<summary>Show the steps</summary>

You need the following.

- The C++ desktop tools of Visual Studio 2022
- CMake 3.22 or later
- Qt 6.8 for MSVC 2022 x64 (with Qt SVG, Qt Multimedia and windeployqt)
- PowerShell 7

Run this in the root of the project, with the path of your own Qt.

```powershell
./build.ps1 -QtDir 'C:/Qt/6.8.3/msvc2022_64' -Package
```

- When the build and the tests succeed, you find `out/app/ScoreVideoChan.exe`.
- It needs the DLLs, plugins, fonts and images in that folder.
- To make the installer, install [Inno Setup 6](https://jrsoftware.org/isdl.php).
- Then use `-Installer` in place of `-Package`.
- The installer does not include MuseScore Studio or FFmpeg.

</details>

## License

- ScoreVideoChan is released under the [GNU General Public License v3.0](LICENSE).
- This includes the transition images and the built-in backgrounds.
- The licenses of Qt, the fonts and other parts are in [installer/THIRD-PARTY.txt](installer/THIRD-PARTY.txt).
- The piece in the pictures is "Hacking to the Gate" by Chiyomaru Shikura.
- The rights to the music and the character belong to their owners.
- The pictures are not covered by the GPL.
