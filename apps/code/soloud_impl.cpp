#include "soloud_impl.h"

#include "soloud.h"
#include "soloud_wav.h"
#include "soloud_openmpt.h"
#include "soloud_error.h"

#include "soloud.h"
#include "soloud_speech.h"

#include <print>
#include <cstdio>
#include <span>

void SoloudAudio::init()
{
	gSoloud.init();
}

void SoloudAudio::deinit()
{
	gSoloud.deinit();
}

std::string get_error(SoLoud::result res)
{
	using namespace SoLoud;

	switch (res)
	{
		case SO_NO_ERROR: 				// = 0, // No error
			return "OK";				
		case INVALID_PARAMETER:			// = 1, // Some parameter is invalid
			return "invalid parameter"; 	
		case FILE_NOT_FOUND: 			// = 2, // File not found
			return "file not found";
		case FILE_LOAD_FAILED: 			// = 3, // File found, but could not be loaded
			return "file failed to load";
		case DLL_NOT_FOUND: 			// = 4, // DLL not found, or wrong DLL
			return "library not found or invalid";
		case OUT_OF_MEMORY: 			// = 5, // Out of memory
			return "out of memory";
		case NOT_IMPLEMENTED: 			// = 6, // Feature not implemented
			return "not implemented";
		default: 						// = 7  // Other error
			return "unknown error";
	}
}

AudioResult SoloudAudio::play_track(std::string_view data)
{
	if (SoLoud::result res = chip.loadMem(reinterpret_cast<const unsigned char*>(data.data()), data.size(), false, false); res == SoLoud::SO_NO_ERROR)
	{
		return AudioHandle
		{
			.handle = gSoloud.play(chip)
		};
	}
	else
	{
		return std::unexpected{std::runtime_error{get_error(res)}};
	}
}

AudioResult SoloudAudio::speak(std::string line, SpeechParams params)
{
	if (SoLoud::result res = speech.setText(line.c_str()); res != SoLoud::SO_NO_ERROR)
	{
		return std::unexpected{std::runtime_error{get_error(res)}};
	}

	if (SoLoud::result res = speech.setParams(
		params.base_freq,
		params.base_speed,
		params.base_declination,
		static_cast<KLATT_WAVEFORM>(params.waveform)); 
	res != SoLoud::SO_NO_ERROR)
	{
		return std::unexpected{std::runtime_error{get_error(res)}};
	}

	SoLoud::handle h = gSoloud.play(speech);

	return AudioHandle
	{
		.handle = h
	};
}

void SoloudAudio::stop(AudioHandle h)
{
	return gSoloud.stop(h.handle);
}

bool SoloudAudio::is_playing(AudioHandle h)
{
	return gSoloud.isValidVoiceHandle(h.handle);
}
