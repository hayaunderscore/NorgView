#include "playlist.hpp"
#include "formats/context.hpp"
#include "formats/organya.hpp"
#include "formats/piyopiyo.hpp"
#include "formats/pxtone.hpp"
#include <fstream>
#include <mutex>
#include <raylib.h>
#include <string>

Playlist::Playlist(std::shared_ptr<MusicContext> ctx)
{
	context = ctx;
}

void Playlist::handleComments(std::string line)
{
	std::string token = line.substr(line.find(":") + 1);

	if (line.starts_with("#DISPLAYTITLE:")) {
		lastDisplayInfo = token;
	} else if (line.starts_with("#PLAYLIST:") && playlistName.empty()) {
		playlistName = token;
	} else if (line.starts_with("#LOOPCOUNT:")) {
		loopCount = std::stoi(token);
	} else if (line.starts_with("#FADELENGTH:")) {
		fade = std::stof(token);
	} else if (line.starts_with("#ALBUMCOVER:")) {
		if (!IsPathAbsolute(token.c_str())) {
			token = GetDirectoryPath(playlistPath.c_str()) + std::string("/") + token;
		}
		if (!FileExists(token.c_str()))
			TraceLog(LOG_WARNING, "PLAYLIST: Playlist album cover doesn't actually exist!");
		albumPicturePath = token;
	}
}

// trim from left
inline std::string& ltrim(std::string& s, const char* t = " \t\n\r\f\v")
{
	s.erase(0, s.find_first_not_of(t));
	return s;
}

// trim from right
inline std::string& rtrim(std::string& s, const char* t = " \t\n\r\f\v")
{
	s.erase(s.find_last_not_of(t) + 1);
	return s;
}

// trim from left & right
inline std::string& trim(std::string& s, const char* t = " \t\n\r\f\v")
{
	return ltrim(rtrim(s, t), t);
}

int Playlist::loadPlaylist(const char* path)
{
	currentTrack = -1;
	loopCount = 2;
	fade = 2.0;
	tracks.clear();

	std::ifstream file(path);
	if (!file.is_open()) {
		TraceLog(LOG_INFO, "PLAYLIST: Failed to open playlist!");
		return 1;
	}

	playlistPath = path;
	albumPicturePath = GetDirectoryPath(playlistPath.c_str()) + std::string("/") + "album.png";

	std::string line;
	while (std::getline(file, line)) {
		line = trim(line); // Trim ts

		if (line.empty()) // Empty fucking nothing here
			continue;

		if (line.starts_with("#")) // comment, handle that in handleComments
		{
			handleComments(line);
			continue;
		}

		if (!IsPathAbsolute(line.c_str())) {
			line = std::string(GetDirectoryPath(path)) + "/" + line;
		}

		if (!FileExists(line.c_str())) {
			TraceLog(LOG_WARNING, "PLAYLIST: Track specified doesn't exist! [%s]", line.c_str());
			continue;
		}

		tracks.push_back(Track { line, lastDisplayInfo });
		lastDisplayInfo.clear();
	}

	if (tracks.empty()) {
		// Went all this far for nothing bruh
		TraceLog(LOG_ERROR, "PLAYLIST: No tracks found in playlist!");
		return 1;
	}

	fadeLen = 44100 * fade;
	framesPlayed = 0;
	fadeStart = 0;

	nextSong();

	return 0;
}

int Playlist::nextSong(int increment)
{
	int val = currentTrack + increment;
	if (val < 0)
		val = 0;
	if (val > tracks.size() - 1) {
		currentTrack = tracks.size();
		return 1;
	}
	return setSong(val);
}

int Playlist::setSong(unsigned int position)
{
	if (shuffle) {
		currentTrack = 0;
		track = Playlist::getRandomSong();
	} else {
		if (position < 0) {
			position = 0;
		}
		if (position > tracks.size() - 1) {
			currentTrack = position;
			return 1;
		}
		track = &tracks[position];
		currentTrack = position;
	}

	// Initialize any contexts we need atm
	std::string ext = GetFileExtension(track->path.c_str());
	if (ext == ".org") {
		if (context->getContextType() != MusicContext::Type::CONTEXT_ORGANYA)
			context.reset(new OrganyaContext());
		int err = context->loadFile(track->path.c_str());
		if (err != ORG_RESULT_SUCCESS) {
			return 1;
		}
	} else if (ext == ".pmd") {
		if (context->getContextType() != MusicContext::Type::CONTEXT_PIYOPIYO)
			context.reset(new PiyoPiyoContext());
		int err = context->loadFile(track->path.c_str());
		if (err != 0) {
			return 1;
		}
	} else if (ext == ".ptcop") {
		if (context->getContextType() != MusicContext::Type::CONTEXT_PXTONE)
			context.reset(new PxtnContext());
		int err = context->loadFile(track->path.c_str());
		if (err != pxtnOK) {
			return 1;
		}
	} else {
		TraceLog(LOG_ERROR, "Invalid file!");
		return 1;
	}

	context->play();

	std::lock_guard<std::mutex> lock(framesMutex);

	// set various things
	framesPlayed = 0;
	TraceLog(LOG_INFO, "song duration %d", (int)context->getSongDuration());
	fadeStart = context->getLoopPoint() + (context->getSongDuration() - context->getLoopPoint()) * loopCount;
	TraceLog(LOG_INFO, "fade start %d", fadeStart);
	TraceLog(LOG_INFO, "fade len %d", fadeLen);
	TraceLog(LOG_INFO, "full song duration %d", getCurrentTrackLength());

	TraceLog(LOG_INFO, "PLAYLIST: Started playing %d / %d", currentTrack + 1, tracks.size());

	return 0;
}

const std::string Playlist::getCurrentSongName() const
{
	if (tracks.empty())
		return "";
	// Fallback to the context's song info title when the title specified is empty
	return track->title.empty() ? context->getSongInfo().title : track->title;
}

const std::string& Playlist::getPlaylistName() const
{
	return playlistName;
}

const std::string& Playlist::getPlaylistPath() const
{
	return playlistPath;
}

const std::string& Playlist::getAlbumPath() const
{
	return albumPicturePath;
}

uint64_t Playlist::getCurrentTrackPosition() const
{
	return framesPlayed;
}

uint64_t Playlist::getCurrentTrackLength() const
{
	return fadeStart + fadeLen;
}

void Playlist::setCurrentTrackPosition(uint64_t pos)
{
	std::lock_guard<std::mutex> lock(framesMutex);
	framesPlayed = pos;
	context->seek(pos);
}

void Playlist::callback(void* samples, uint32_t len)
{
	uint64_t end = getCurrentTrackLength();

	std::unique_lock<std::mutex> lock(framesMutex, std::try_to_lock);
	if (!lock.owns_lock() || context->isPaused()) {
		return;
	}

	context->callback(samples, len);

	short* out = (short*)samples;
	for (size_t i = 0; i < len; i++) {
		uint64_t pos = framesPlayed + i;
		if (pos < fadeStart)
			continue;

		float t = (float)(end - pos) / (float)fadeLen;
		float gain = t * t;

		out[i * 2] *= gain;
		out[i * 2 + 1] *= gain;
	}

	framesPlayed += len;
}

bool Playlist::checkForNewSong() const
{
	return framesPlayed >= getCurrentTrackLength();
}

bool Playlist::valid() const
{
	return !tracks.empty();
}

bool Playlist::ended() const
{
	return (currentTrack >= tracks.size() || currentTrack < 0);
}

void Playlist::updateContext(std::shared_ptr<MusicContext> ctx)
{
	context = ctx;
}

std::shared_ptr<MusicContext> Playlist::getContext()
{
	return context;
}

void Playlist::generateBag()
{
	bag.clear();
	for (auto& track : tracks) {
		bag.push_back(&track);
	}
	for (size_t i = bag.size() - 1; i > 0; i--) {
		size_t j = GetRandomValue(0, i);
		Track* temp = bag[i];
		bag[i] = bag[j];
		bag[j] = temp;
	}
}

const Track* Playlist::getRandomSong()
{
	if (bag.size() == 0) {
		TraceLog(LOG_INFO, "PLAYLIST: Shuffling playlist...");
		generateBag();
	}
	const Track* pick = bag[bag.size() - 1];
	bag.pop_back();
	return pick;
}

void Playlist::setShuffle(bool on)
{
	bool last = shuffle;
	shuffle = on;
	if (valid() && !ended()) {
		if (!last && shuffle) { // Turned on shuffle
			auto it = std::remove_if(bag.begin(), bag.end(), [&](Track* n) {
				return &tracks[currentTrack] == n;
			});
			bag.erase(it, bag.end());
		} else if (last && !shuffle) { // Turned off shuffle
			for (size_t i = 0; i < tracks.size() - 1; i++) {
				if (&tracks[i] == track) {
					currentTrack = i;
					break;
				}
			}
		}
	}
}
