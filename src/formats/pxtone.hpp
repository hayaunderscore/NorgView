#pragma once

#include "context.hpp"

#include <pxtnError.h>
#include <pxtnService.h>

class PxtnContext : public MusicContext {
private:
	pxtnService* pxtn;
	bool pxtnPlaying = false;

public:
	void seek(float time) override;
	void play(void) override;
	void pause(void) override;
	void callback(void* samples, uint32_t len) override;
	int loadFile(const char* path) override;

	float getCurrentTime() override;
	float getSongDuration() override;
	float getLoopPoint() override;

	PxtnContext();
	~PxtnContext() override;
};
