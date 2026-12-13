# Sibelius Theatre

In the forest auditorium, the selected poster has a gold frame and a SELECTED label. Turn toward the screen to browse. Left and Right on the keyboard or D-pad move between films and wrap at either end. Press E, Enter or Xbox X to play or stop. F or Xbox Y switches full screen on and off during playback. The menu remembers your choice until the forest theatre is reloaded.

## Adding a film

1. Put a finished MP4 and a landscape JPEG with the same base name in [Content/Movies](../Content/Movies). Both existing films use H.264, 8-bit 4:2:0 video and AAC stereo. A still about 1280 pixels wide works well. Leave room at its edges for the menu crop.
2. In [Programme.txt](../Content/Movies/Programme.txt), add one line with the base name, title and a short running time. Separate the fields with vertical bars. For a movie and poster named Harbour.mp4 and Harbour.jpg, the line would be:

       Harbour | Harbour | 5 MIN

3. Put the feature first. The first available film appears on both street signs. The auditorium shows two choices at a time, and the arrows reach every entry. Keep the file in UTF-8. Lines starting with # are comments. Remove a line to hide a film without deleting its source files.
4. Restart the game. For a quick local test in an existing Windows build, copy the files and updated programme into Windows/SibeliusGame/Content/Movies in that build. Keep the project copy up to date for future builds.

The running time is just a label. The player reads dimensions and playback duration from the movie. Missing films are skipped, and a film with missing cover art can still play. An empty programme leaves the projector off.

The movie files are staged loose with the project’s Movies directory. A local programme change does not publish an update to Steam.
