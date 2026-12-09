#pragma once

#include "audio_base.h"

#include "soloud.h"
#include "soloud_openmpt.h"
#include "soloud_speech.h"

class SoloudAudio : public IAudioBase
{
public:

	void init() override;
	void deinit() override;
	AudioResult play_track(std::string_view data) override;
	AudioResult speak(std::string line, SpeechParams params) override;
	void stop(AudioHandle h) override;
	bool is_playing(AudioHandle h) override;

private:

	SoLoud::Soloud gSoloud;
	SoLoud::Openmpt chip;
	SoLoud::Speech speech;

};