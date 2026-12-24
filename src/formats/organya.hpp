#pragma once

#include "../thirdparty/organya.h"
#include "context.hpp"
#include <raylib.h>

class OrganyaContext : public MusicContext {
private:
	organya_context context;

public:
	void seek(float time) override;
	void play(void) override;
	void pause(void) override;
	void callback(void* samples, uint32_t len) override;
	int loadFile(const char* path) override;

	float getCurrentTime() override;
	float getSongDuration() override;
	float getLoopPoint() override;
	bool isPaused() override;

	OrganyaContext();
	~OrganyaContext() override;
};
