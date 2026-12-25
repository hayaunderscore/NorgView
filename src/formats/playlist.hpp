#pragma once

#include "context.hpp"
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct Track {
	std::string path;
	std::string title;
};

class Playlist {
private:
	std::string playlistName;
	std::string lastDisplayInfo;
	std::string playlistPath;
	std::string albumPicturePath;

	int loopCount = 2;
	float fade = 4.0;

	std::shared_ptr<MusicContext> context;
	std::vector<Track> tracks;
	const Track* track;
	int currentTrack = -1;

	// Fade out logics
	std::mutex framesMutex;
	std::atomic<uint64_t> framesPlayed = 0;
	uint64_t fadeStart = 0;
	uint64_t fadeLen = 0;

	void handleComments(std::string line);

	bool shuffle = false;
	std::vector<Track*> bag;

	void generateBag();
	const Track* getRandomSong();

public:
	void setShuffle(bool on);

	int loadPlaylist(const char* path);
	int nextSong(int increment = 1);
	int setSong(unsigned int position = 0);
	const std::string getCurrentSongName() const;
	const std::string& getPlaylistName() const;
	const std::string& getPlaylistPath() const;
	const std::string& getAlbumPath() const;
	void unloadPlaylist();

	void callback(void* samples, uint32_t len);
	uint64_t getCurrentTrackLength() const;
	uint64_t getCurrentTrackPosition() const;
	void setCurrentTrackPosition(uint64_t pos);
	bool checkForNewSong() const;

	bool valid() const;
	bool ended() const;

	void updateContext(std::shared_ptr<MusicContext> ctx);
	std::shared_ptr<MusicContext> getContext();

	Playlist(std::shared_ptr<MusicContext> ctx);
};
