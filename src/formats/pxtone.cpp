#include "pxtone.hpp"
#include "formats/context.hpp"
#include "pxtnError.h"
#include "pxtnService.h"

#include <raylib.h>
#include <stdio.h>

#include "../track_names.hpp"

static bool _pxtn_r(void* user, void* p_dst, int32_t size, int32_t num)
{
	int i = fread(p_dst, size, num, (FILE*)user);
	if (i < num) {
		return false;
	}
	return true;
}

static bool _pxtn_w(void* user, const void* p_dst, int32_t size, int32_t num)
{
	int i = fwrite(p_dst, size, num, (FILE*)user);
	if (i < num) {
		return false;
	}
	return true;
}

static bool _pxtn_s(void* user, int32_t mode, int32_t size)
{
	if (fseek((FILE*)user, size, mode) < 0) {
		return false;
	}
	return true;
}

static bool _pxtn_p(void* user, int32_t* p_pos)
{
	int i = ftell((FILE*)user);
	if (i < 0) {
		return false;
	}
	*p_pos = i;
	return true;
}

PxtnContext::PxtnContext()
{
	contextType = CONTEXT_PXTONE;

	int ret = 0;
	pxtn = new pxtnService(_pxtn_r, _pxtn_w, _pxtn_s, _pxtn_p);

	ret = pxtn->init();
	if (ret != pxtnOK) {
		TraceLog(LOG_FATAL, "PXTONE: Could not initialize pxtone context!");
		delete pxtn;
		return;
	}

	if (!pxtn->set_destination_quality(2, 44100)) {
		TraceLog(LOG_FATAL, "PXTONE: Could not set destination quality!");
		delete pxtn;
		return;
	}

	TraceLog(LOG_INFO, "PXTONE: Successfully initialized pxtone");
}

PxtnContext::~PxtnContext()
{
	pxtnPlaying = false;
	if (!pxtn)
		return;
	pxtn->evels->Release();
	delete pxtn;
}

float PxtnContext::getClockRate() const
{
	return (float)(60.0f * (double)44100 / ((double)pxtn->master->get_beat_tempo() * (double)pxtn->master->get_beat_clock()));
}

bool PxtnContext::seekLock(float time)
{
	// Oddly, the pxtone library lacks a way to easily seek into a position...
	pxtnVOMITPREPARATION prep { };
	prep.flags |= pxtnVOMITPREPFLAG_loop;
	prep.start_pos_sample = 0.0;
	if (time > 0.0) {
		prep.start_pos_sample = time;
	}
	prep.master_volume = 1.0f;

	if (!pxtn->moo_preparation(&prep)) {
		TraceLog(LOG_ERROR, "PXTONE: Could not initialize moo");
		return false;
	}
	return true;
}

void PxtnContext::seek(float time)
{
	std::lock_guard<std::mutex> lock(pxtnMutex);
	if (pxtn)
		pxtnPlaying = seekLock(time);
}

void PxtnContext::pause()
{
	pxtnPlaying = false;
}

void PxtnContext::play()
{
	TraceLog(LOG_INFO, "PXTONE: Playing");
	pxtnPlaying = true;
}

bool PxtnContext::isPaused()
{
	return !pxtnPlaying;
}

void PxtnContext::callback(void* samples, uint32_t len)
{
	// This is such a stupid way of handling audio callbacks Pixel
	const int bytes = len * 2 * sizeof(int16_t);

	std::unique_lock<std::mutex> lock(pxtnMutex, std::try_to_lock);
	if (!lock.owns_lock() || !pxtn || !pxtnPlaying) {
		memset(samples, 0, bytes);
		return;
	}

	if (!pxtn->Moo(samples, bytes))
		pxtnPlaying = false;
}

int PxtnContext::loadFile(const char* path)
{
	pxtnPlaying = false;

	int ret = 0;

	FILE* f = fopen(path, "rb");
	if (!f) {
		TraceLog(LOG_ERROR, "PXTONE: Failed to open pxtone file! [%s]", path);
		return 1;
	}

	std::lock_guard<std::mutex> lock(pxtnMutex);

	ret = pxtn->read(f);
	if (ret != pxtnOK) {
		TraceLog(LOG_ERROR, "PXTONE: Failed to decode pxtone file! [%s]", path);
		return 1;
	}

	ret = pxtn->tones_ready();
	if (ret != pxtnOK) {
		TraceLog(LOG_ERROR, "PXTONE: Failed to setup tones!");
		pxtn->clear();
		return 1;
	}

	pxtn->moo_get_total_sample();

	fclose(f);

	int size;
	uint8_t* data = LoadFileData(path, &size);
	unsigned int* hash = ComputeSHA1(data, size);
	char hex[41] = { };
	for (size_t i = 0; i < 5; i++) {
		snprintf(hex + (i * 8), 9, "%08x", hash[i]);
	}
	UnloadFileData(data);
	TraceLog(LOG_INFO, "%s", hex);

	if (!seekLock(0.0)) // Actually initializes the moo
		return 1;

	if (ptcopTitles.contains(hex)) {
		songInfo.title = ptcopTitles.at(hex);
	} else if (pxtn->text->is_name_buf()) {
		int size = 0;
		const char* buf = pxtn->text->get_name_buf(&size);
		songInfo.title = std::string(buf, size);
	} else {
		songInfo.title = GetFileNameWithoutExt(path);
	}

	TraceLog(LOG_INFO, "PXTONE: Successfully loaded file [%s]", path);

	pxtnPlaying = true;
	return 0;
}

float PxtnContext::getCurrentTime()
{
	return pxtn->moo_get_now_clock() * getClockRate();
}

float PxtnContext::getSongDuration()
{
	return pxtn->moo_get_end_clock() * getClockRate();
}

float PxtnContext::getLoopPoint()
{
	return pxtn->moo_get_sampling_repeat();
}

float PxtnContext::getBPM()
{
	return pxtn->master->get_beat_tempo();
}
