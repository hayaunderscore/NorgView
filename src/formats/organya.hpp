#pragma once

#include "../thirdparty/organya.h"
#include "context.hpp"
#include <cstdint>
#include <raylib.h>

class OrganyaContext : public MusicContext {
private:
	organya_context context;

	uint64_t get_samples(float tick);
	float get_ticks(uint64_t samples);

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

	OrganyaContext();
	~OrganyaContext() override;
};
