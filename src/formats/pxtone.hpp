#pragma once

#include "context.hpp"

#include <pxtnError.h>
#include <pxtnService.h>

#include <atomic>
#include <mutex>

class PxtnContext : public MusicContext {
private:
	pxtnService* pxtn;
	std::mutex pxtnMutex;
	std::atomic<bool> pxtnPlaying { false };

	bool seekLock(float time);
	float getClockRate() const;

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

	PxtnContext();
	~PxtnContext() override;
};
