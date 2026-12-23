#include "organya.hpp"
#include "../thirdparty/organya.h"
#include "formats/context.hpp"
#include <battery/embed.hpp>
#include <cstring>
#include <raylib.h>

#define ORGANYA_SAMPLE_RATE 44100

static void organya_callback(void* samples, unsigned int len);

OrganyaContext::OrganyaContext()
{
	contextType = CONTEXT_ORGANYA;

	if (organya_context_init_ex(&context, ORG_COMPAT_LEGACY_PAUSING) != ORG_RESULT_SUCCESS) {
		TraceLog(LOG_FATAL, "ORGANYA: Could not initialize organya context!");
		return;
	}

	organya_context_set_sample_rate(&context, ORGANYA_SAMPLE_RATE);
	organya_context_set_interpolation(&context, ORG_INTERPOLATION_CUBIC);
	organya_context_set_output_format(&context, ORG_OUTPUT_FORMAT_S16, true);
	organya_context_set_volume(&context, 1.0);

	int err = 0;
	std::string soundbankPath = GetApplicationDirectory() + std::string("default.wdb");
	if (FileExists(soundbankPath.c_str())) {
		err = organya_context_load_soundbank_file(&context, soundbankPath.c_str());
	}
	if (err != ORG_RESULT_SUCCESS || !FileExists(soundbankPath.c_str())) {
		auto soundbank = b::embed<"resources/default.wdb">().vec();
		err = organya_context_read_soundbank(&context, (const org_uint8*)soundbank.data(), soundbank.size());
	}

	if (err != ORG_RESULT_SUCCESS) {
		TraceLog(LOG_FATAL, "ORGANYA: Could not initialize the default soundfont!");
		organya_context_deinit(&context);
		return;
	}

	TraceLog(LOG_INFO, "ORGANYA: Successfully initialized");
}

OrganyaContext::~OrganyaContext()
{
	organya_context_deinit(&context);
	TraceLog(LOG_INFO, "ORGANYA: Successfully deinitialized");
}

void OrganyaContext::seek(float time)
{
	organya_context_seek(&context, time);
}

void OrganyaContext::pause()
{
	organya_context_pause(&context);
}

void OrganyaContext::play()
{
	organya_context_resume(&context);
}

int OrganyaContext::loadFile(const char* path)
{
	std::lock_guard lock(mutex);
	int err = organya_context_load_song_file(&context, path);
	if (err == ORG_RESULT_SUCCESS) {
		TraceLog(LOG_INFO, "ORGANYA: Successfully loaded song file %s", path);
		const organya_comments* comments = organya_context_get_song_comments(&context);
		songInfo.title = std::string(comments->title[0] ? comments->title : GetFileNameWithoutExt(path));
		play();
	}
	return err;
}

void OrganyaContext::callback(void* samples, uint32_t len)
{
	std::unique_lock<std::mutex> lock(mutex, std::try_to_lock);
	if (!lock.owns_lock()) {
		memset(samples, 0, len);
		return;
	}
	organya_context_generate_samples(&context, (short*)samples, len);
}

float OrganyaContext::getCurrentTime()
{
	return (float)context.position;
}

float OrganyaContext::getSongDuration()
{
	return (float)context.song.repeat_end;
}

float OrganyaContext::getLoopPoint()
{
	return (float)context.song.repeat_start;
}
