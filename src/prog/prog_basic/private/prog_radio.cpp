#include "prog_basic.h"

#include "audio_base.h"

#include "CLI/CLI.hpp"

#include <string>
#include <vector>
#include <print>

#include <signal.h>

ProcessTask Programs::CmdRadio(Proc& proc, std::vector<std::string> args)
{

    IAudioBase* audio = proc.owning_os->get_audio();

    if (audio == nullptr)
    {
        proc.errln("No audio engine installed.");
        co_return 1;
    }

    CLI::App app{"A program for playing bangin' tunes!"};
	app.allow_windows_style_options(false);

	struct RadioArgs
	{
		FilePath path{};
	} params{};

	app.add_option("-p,--path,PATH", params.path, "The audio file to play.")->required();

	try
	{
		std::ranges::reverse(args);
		args.pop_back();
        app.parse(std::move(args));
    }
	catch(const CLI::ParseError& e)
	{
		int res = app.exit(e, proc.s_out, proc.s_err);
        co_return res;
    }

    params.path.make_absolute(proc.get_var("PWD"));

    auto scope = proc.fs.open(params.path, FileAccessFlags::Read);

    auto res = scope.and_then([&](const FileScope& scope)
    {
        return proc.fs.read(scope.fd());
    })
    .transform_error([](std::error_condition err)
    {
        return std::runtime_error(err.message());
    })
    .and_then([&](std::string_view data) -> AudioResult
    {
        return audio->play_track(data);
    });

    if (not res)
    {
        proc.errln("radio: '{}': {}.", params.path, res.error().what());
        co_return 1;
    }

    AudioHandle h = res.value();

    while (audio->is_playing(h))
    {
        co_await proc.wait(1.f);
        if (proc.has_signal(SIGTERM))
        {
            audio->stop(h);
            break;
        }
    }

    co_return 0;
}