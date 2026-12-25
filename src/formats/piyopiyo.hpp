#pragma once

// Heavily based on alula's piyoplay (https://github.com/alula/piyoplay/blob/master/main.cpp)

#include "formats/context.hpp"
#include <array>
#include <battery/embed.hpp>
#include <functional>
#include <vector>

class PiyoPiyoContext : public MusicContext {
	class Track {
	public:
		char waveform[0x100];
		unsigned char envelope[0x40];
		unsigned char octave;
		unsigned int length;
		unsigned int volume;
		unsigned int activeMask = 0;
		float volLeft = 1.0f;
		float volRight = 1.0f;
		float volMix = 1.0f;
		float volMixLow = 1.0f;
		float timers[24];
		float fphases[24];
		int phases[24];
		std::vector<unsigned int> notes;
	};

private:
	unsigned int currTick = 0;
	unsigned int notePtr = 0;

	bool loaded = false;
	bool paused = false;

protected:
	constexpr static int freqTbl[12] = { 1551, 1652, 1747, 1848, 1955, 2074, 2205, 2324, 2461, 2616, 2770, 2938 };
	// constexpr static int panTbl[8] = {-2560, -1600, -760, -320, 0, 320, 760, 1640};
	constexpr static int panTbl[8] = { 2560, 1600, 760, 320, 0, -320, -760, -1640 };
	constexpr static float gain = 0.7;

	unsigned int sampleRate = 44100;
	// unsigned int sampleRate = 11025;
	unsigned int millisPerTick = 0;
	int repeatTick = 0;
	int endTick = 0;
	int records = 0;

	std::array<Track, 4> tracks;

	bool load(std::function<bool(void* data, unsigned int len)> reader);
	[[gnu::hot]] void render(short* samples, uint32_t sampleCount);

public:
	void seek(float time) override;
	void play(void) override;
	void pause(void) override;
	void callback(void* samples, uint32_t len) override;
	int loadFile(const char* path) override;

	float getCurrentTime() override;
	float getSongDuration() override;
	float getLoopPoint() override;
	float getBPM() override;

	bool isPaused() override;

	PiyoPiyoContext() { contextType = CONTEXT_PIYOPIYO; }
	~PiyoPiyoContext() { };
};
