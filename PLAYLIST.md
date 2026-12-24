# Playlist format (`.p3u8`)

NorgView allows the usage of a separate playlist file, with the file extension `.p3u8`.

This is a variation of the m3u playlist standard.

Like in m3u, it only needs a series of paths to each music file:

```
kb_dataslot.ptcop
kb_stg01a.ptcop
kb_station_a.ptcop
```

# Metadata comments

Specific comments prefixed with `#` can have different effects to how things are displayed.

## `#PLAYLIST`

Sets the playlist title.

Usage: `#PLAYLIST:Playlist Name`

## `#DISPLAYTITLE`

Sets the display title for the next track. Resets after said track is defined.

Usage:
```
#DISPLAYTITLE:Ikachan
Ikachan (PiyoPiyo Timing).pmd
```

## `#LOOPCOUNT`

Sets the loop count for the entire playlist. Default is 2.

Usage: `#LOOPCOUNT:4`

## `#FADELENGTH`

Sets the fade length, in seconds. Default is 2 seconds.

Usage: `#FADELENGTH:4.0`

## `#ALBUMCOVER`

Sets the path to the "album cover", for use as a background for that specific playlist. 
Uses `album.png` by default. If it doesn't exist, the default background is used instead.

Usage `#ALBUMCOVER:ame.png`
