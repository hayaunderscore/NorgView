#include "piyopiyo.hpp"
#include <battery/embed.hpp>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <raylib.h>
#include <raymath.h>

// Sample data
#define SAMPLE_DATA_DEFINITION(f)                                                                       \
	static const auto f##_wav = (unsigned char*)(b::embed<("resources/piyopiyo/" #f ".wav")>().data()); \
	static const auto f##_wav_len = b::embed<("resources/piyopiyo/" #f ".wav")>().size();

SAMPLE_DATA_DEFINITION(BASS1)
SAMPLE_DATA_DEFINITION(BASS2)
SAMPLE_DATA_DEFINITION(SNARE1)
SAMPLE_DATA_DEFINITION(HAT1)
SAMPLE_DATA_DEFINITION(HAT2)
SAMPLE_DATA_DEFINITION(SYMBAL1)

#undef SAMPLE_DATA_DEFINITION

const static std::pair<unsigned char*, unsigned int> percussion_samples[24] = {
	{ &BASS1_wav[0x3a], BASS1_wav_len - 0x3a }, // BASS1
	{ &BASS1_wav[0x3a], BASS1_wav_len - 0x3a }, // BASS1
	{ &BASS2_wav[0x3a], BASS2_wav_len - 0x3a }, // BASS2
	{ &BASS2_wav[0x3a], BASS2_wav_len - 0x3a }, // BASS2
	{ &SNARE1_wav[0x3a], SNARE1_wav_len - 0x3a }, // SNARE1
	{ &SNARE1_wav[0x3a], SNARE1_wav_len - 0x3a }, // SNARE1
	{ &SNARE1_wav[0x3a], SNARE1_wav_len - 0x3a }, // SNARE1
	{ &SNARE1_wav[0x3a], SNARE1_wav_len - 0x3a }, // SNARE1
	{ &HAT1_wav[0x3a], HAT1_wav_len - 0x3a }, // HAT1
	{ &HAT1_wav[0x3a], HAT1_wav_len - 0x3a }, // HAT1
	{ &HAT2_wav[0x3a], HAT2_wav_len - 0x3a }, // HAT2
	{ &HAT2_wav[0x3a], HAT2_wav_len - 0x3a }, // HAT2
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
	{ &SYMBAL1_wav[0x3a], SYMBAL1_wav_len - 0x3a }, // SYMBAL1
};

template <class T>
constexpr static T clamp(T val, T min, T max)
{
	return std::min(std::max(val, min), max);
}

[[gnu::hot]] void PiyoPiyoContext::render(short* samples, uint32_t sampleCount)
{
	if (!loaded) {
		memset(samples, 0, sampleCount);
		return;
	}

	if (paused)
		return;

	const uint32_t samplesPerTick = sampleRate * millisPerTick / 1000;
	const float sampPhase = 22050.f / (float)(sampleRate);

	for (unsigned int i = 0; i < sampleCount; i++) {
		if (currTick-- <= 0) {
			currTick = samplesPerTick;

			for (auto& track : tracks) {
				if (notePtr < track.notes.size()) {
					track.activeMask = track.notes[notePtr];
				} else {
					track.activeMask = 0;
				}

				for (int n = 0; n < 24; n++) {
					if ((track.activeMask & (1 << n)) != 0) {
						track.timers[n] = (&track != &tracks[3]) ? track.length : percussion_samples[n].second;
						track.phases[n] = 0;
						track.fphases[n] = 0;
					}
				}

				if (&track != &tracks[3]) {
					// melody
					track.volMix = pow(10.0, clamp(((int)track.volume - 300) * 8, -10000, 0) / 2000.0);
				} else {
					// percussion
					track.volMix = pow(10.0, clamp(((int)track.volume - 300) * 8, -10000, 0) / 2000.0);
					track.volMixLow = pow(10.0, clamp((((7 * (int)track.volume) / 10) - 300) * 8, -10000, 0) / 2000.0);
				}

				if ((track.activeMask & 0xff000000) != 0) {
					int pan = (panTbl[clamp(track.activeMask >> 24u, 1u, 7u)]);
					track.volLeft = pow(10.0, clamp(pan, -10000, 0) / 2000.0);
					track.volRight = pow(10.0, clamp(-pan, -10000, 0) / 2000.0);
				}
			}

			notePtr++;
		}

		if (notePtr >= endTick) {
			notePtr = repeatTick;
		}

		samples[i * 2] = 0;
		// samples[i * 2 + 1] = 0;
		samples[i * 2 + 1] &= 0xff00;

		for (auto& track : tracks) {

			for (int n = 0; n < 24; n++) {
				if (track.timers[n] <= 0.0f)
					continue;

				track.timers[n] -= sampPhase;

				if (&track != &tracks[3]) {
					const int envelope = 2 * track.envelope[64 * (track.length - int(track.timers[n])) / track.length];
					const int octShift = (1 << track.octave);

					track.phases[n] += (octShift * ((n < 12) ? (freqTbl[n] / 16.0f) : (freqTbl[n - 12] / 8.0f))) * sampPhase;
					const float tp = track.phases[n] / 256.0f;
					const int tpi = int(tp);
					const int phf = tp - tpi;

					const float s0 = (float)track.waveform[tpi & 0xff];
					const float s1 = (float)track.waveform[(tpi + octShift) & 0xff];
					const int s = int(s0 + phf * (s1 - s0)) * envelope;

					samples[i * 2] = clamp(int(samples[i * 2]) + int(s * track.volMix * track.volLeft * gain), -32768, 32767);
					samples[i * 2 + 1] = clamp(int(samples[i * 2 + 1]) + int(s * track.volMix * track.volRight * gain), -32768, 32767);
				} else {
					track.fphases[n] += sampPhase;
					const int ph = int(track.fphases[n]);
					const int ph2 = ph + int((ph + 1) != percussion_samples->second);
					const float phf = track.fphases[n] - ph;

					if (ph >= percussion_samples[n].second)
						continue;

					const float v0 = float(int(percussion_samples[n].first[ph]) - 0x80);
					const float v1 = float(int(percussion_samples[n].first[ph2]) - 0x80);

					float p = (v0 + phf * (v1 - v0)) * 256 * (((n & 1) != 0) ? track.volMixLow : track.volMix);

					samples[i * 2] = clamp(int(samples[i * 2]) + int(p * track.volLeft * gain), -32768, 32767);
					samples[i * 2 + 1] = clamp(int(samples[i * 2 + 1]) + int(p * track.volRight * gain), -32768, 32767);
				}
			}
		}

		// samples[i * 2] *= gain;
		// samples[i * 2 + 1] *= gain;
	}
}

bool PiyoPiyoContext::load(std::function<bool(void* data, unsigned int len)> reader)
{
	loaded = false;

	char magic[3];
	char ignored[5];

	if (!reader(&magic, sizeof(magic)))
		return false;
	if (!reader(&ignored, sizeof(ignored)))
		return false;
	if (!reader(&millisPerTick, sizeof(int)))
		return false;
	if (!reader(&repeatTick, sizeof(int)))
		return false;
	if (!reader(&endTick, sizeof(int)))
		return false;
	if (!reader(&records, sizeof(int)))
		return false;

	for (int i = 0; i < 3; i++) {
		if (!reader(&tracks[i].octave, sizeof(char)))
			return false;
		if (!reader(&ignored, sizeof(char) * 3))
			return false;
		if (!reader(&tracks[i].length, sizeof(int)))
			return false;
		if (!reader(&tracks[i].volume, sizeof(int)))
			return false;
		if (!reader(&ignored, sizeof(int)))
			return false;
		if (!reader(&ignored, sizeof(int)))
			return false;
		if (!reader(&tracks[i].waveform, sizeof(Track::waveform)))
			return false;
		if (!reader(&tracks[i].envelope, sizeof(Track::envelope)))
			return false;
	}

	if (!reader(&tracks[3].volume, sizeof(int)))
		return false;

	for (auto& track : tracks) {
		track.notes.resize(records);
		if (!reader(track.notes.data(), sizeof(unsigned int) * track.notes.size()))
			return false;
	}

	loaded = true;

	return true;
}

void PiyoPiyoContext::callback(void* samples, uint32_t len)
{
	render((short*)samples, len);
}

int PiyoPiyoContext::loadFile(const char* path)
{
	FILE* f = fopen(path, "rb");
	if (!f) {
		TraceLog(LOG_ERROR, "PIYOPIYO: Failed to open PiyoPiyo file! [%s]", path);
		return 1;
	}

	bool loaded = load([&](void* data, uint32_t len) -> bool {
		return fread(data, 1, len, f);
	});

	if (!loaded) {
		TraceLog(LOG_ERROR, "PIYOPIYO: Failed to decode PiyoPiyo file! [%s], path");
		fclose(f);
		return 1;
	}

	// PiyoPiyo files don't have metadata, so just fill in the title from the file name
	songInfo.title = GetFileNameWithoutExt(path);
	seek(0.0);

	TraceLog(LOG_INFO, "%.f", getBPM());

	fclose(f); // Somehow forgot to close this... oops
	return 0;
}

void PiyoPiyoContext::seek(float time)
{
	const uint32_t samplesPerTick = sampleRate * millisPerTick / 1000;
	int tick = time / samplesPerTick;

	// wrap around
	if (tick >= endTick) {
		const int len = endTick - repeatTick;
		tick = repeatTick + (len ? (tick - repeatTick) % len : 0);
	}

	notePtr = tick;
	currTick = 0;

	for (auto& track : tracks) {
		for (int n = 0; n < 24; n++) {
			track.timers[n] = 0;
			track.phases[n] = 0;
			track.fphases[n] = 0;
		}
		track.activeMask = 0;

		// Find most recent pan volume
		track.volLeft = 1.0f;
		track.volRight = 1.0f;

		for (int k = 0; k < tick && k < track.notes.size(); k++) {
			if ((track.notes[k] & 0xff000000) != 0) {
				int pan = (panTbl[clamp(track.notes[k] >> 24u, 1u, 7u)]);
				track.volLeft = pow(10.0, clamp(pan, -10000, 0) / 2000.0);
				track.volRight = pow(10.0, clamp(-pan, -10000, 0) / 2000.0);
			}
		}
	}
}

void PiyoPiyoContext::pause()
{
	paused = true;
	currTick = 0;
}

void PiyoPiyoContext::play()
{
	paused = false;
}

bool PiyoPiyoContext::isPaused()
{
	return paused;
}

float PiyoPiyoContext::getCurrentTime()
{
	const uint32_t samplesPerTick = sampleRate * millisPerTick / 1000;
	return notePtr * samplesPerTick;
}

float PiyoPiyoContext::getSongDuration()
{
	const uint32_t samplesPerTick = sampleRate * millisPerTick / 1000;
	return endTick * samplesPerTick;
}

float PiyoPiyoContext::getLoopPoint()
{
	const uint32_t samplesPerTick = sampleRate * millisPerTick / 1000;
	return repeatTick * samplesPerTick;
}

float PiyoPiyoContext::getBPM()
{
	// This can be annoyingly inconsistent.
	return 60000.0f / (millisPerTick * 4);
}
