# NorgView

Pretty basic cross platform OrgView clone.

Supports Organya (Cave Story), PiyoPiyo (Ikachan) and PxTone (Kero Blaster) sound formats. Also supports [playlists](PLAYLIST.md).

![NorgView interface](readme/norgview.png)

![NorgView interface featuring a playlist](readme/norgview2.png)

# Why?

Yes, you can already play all of these audio formats outside of the games, though they:

- Are exclusive to Windows
- Proprietary
- Really fucking old in the case of OrgView and PiyoPiyoPlayer

Command line players for all these formats also exist made by the community, though I wanted something that looked like OrgView.

# Known Issues

- Playing PiyoPiyo files may crash the program. I'm not exactly sure why this happens, since everything should be mitigated already with a mutex, but it still does (????)
