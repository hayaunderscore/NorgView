#pragma once

#include "../thirdparty/miniaudio.h"
#include <cstdint>
#include <raylib.h>
#include <string>

class MusicContext {
public:
	enum Type {
		CONTEXT_NONE,
		CONTEXT_ORGANYA,
		CONTEXT_PIYOPIYO,
		CONTEXT_PXTONE,
	};

	struct Info {
		std::string title;
	};

	virtual void seek(float time) { }
	virtual void play(void) { }
	virtual void pause(void) { }
	virtual void callback(void* samples, uint32_t len) { }
	virtual int loadFile(const char* path) { return 0; }

	virtual float getCurrentTime() { return 0; }
	virtual float getSongDuration() { return 0; }
	virtual float getLoopPoint() { return 0; }
	virtual float getBPM() { return 0; }
	virtual bool isPaused() { return false; }

	Type getContextType() const { return contextType; }
	Info getSongInfo() const { return songInfo; }

	virtual ~MusicContext() { }

protected:
	Type contextType = CONTEXT_NONE;
	Info songInfo;
};
