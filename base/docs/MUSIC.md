# Your own music

The radio can play your own songs, on up to eight stations.

1. Put a folder for each station into `/data/openleonida/music/` on the console, for example over FTP. The folder's name
   is the name of the station.
2. Put songs into it: MP3, FLAC, OGG (Vorbis) or WAV, at most 160 for each station.
3. If you like, add a picture: a PNG or JPEG with any name.
4. In the full menu, open Screen & sound > Radio & my music > My music, and press "Look for new songs" if the game was running
   already. Then switch on "My music on the radio".

```
music/
    a song.mp3            plays on the station "My music"
    Night drive/
        first song.mp3
        second song.flac
        cover.jpg
```

Songs that are in no folder are a station of their own, called "My music". A folder without songs is left out, and folders
inside of it are not looked at.

The picture is shown as a square, so what is too wide or too high is cut off on both sides. It can have up to 8 MB and
4 million pixels, such as 2048 x 2048. When there are several, the first one by name is used.
A station without a picture shows a record.

If something is missing, `/data/openleonida/loader.log` says why, in the lines that start with "music:".
