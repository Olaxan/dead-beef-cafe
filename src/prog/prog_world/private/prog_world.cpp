#include "prog_world.h"

#include "proc.h"
#include "world.h"
#include "host_utils.h"
#include "os.h"
#include "core/worldgen.h"

#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/screen.hpp>
#include <ftxui/component/app.hpp>             // for Component, App
#include <ftxui/component/captured_mouse.hpp>  // for ftxui
#include <ftxui/component/component.hpp>  // for Slider, Checkbox, Vertical, Renderer, Button, Input, Menu, Radiobox, Toggle
#include <ftxui/component/component_base.hpp>  // for ComponentBase
#include <ftxui/dom/elements.hpp>  // for separator, operator|, Element, size, xflex, text, WIDTH, hbox, vbox, EQUAL, border, GREATER_THAN

#include "world_data.h"
#include "worldgen_config_source.h"
#include "locale_config_source.h"

#include "CLI/CLI.hpp"
#include "ftxui_host.h"

#include <algorithm>
#include <string>
#include <cstdlib>
#include <print>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <vector>

#include <iso646.h>

using namespace DBC::WorldGen;

template<typename T>
const T& get_random_from_vector(std::mt19937& gen, std::vector<T>& v)
{
	assert(v.size());
	std::uniform_int_distribution<std::size_t> r{0, v.size() - 1};
	std::size_t idx = r(gen);
	return v.at(idx);
}

ProcessTask Programs::CmdWorld(Proc& proc, std::vector<std::string> args)
{
	CLI::App app{"A program for querying an existing DBC world, or generating a new one from parameters."};
	CLI::App* gen_app = app.add_subcommand("generate", "Generate a world");
	
	app.require_subcommand(1);

	/* subcmd: generate */
	struct GenParams
	{
		std::filesystem::path genfile_path{"assets/world/default.json"};
		std::filesystem::path locale_dir_path{"assets/locale"};
		uint32_t seed{0};
	} gen_params{};
	
	gen_app->add_option("-f", gen_params.genfile_path, "Path to the generation params file.")->capture_default_str();
	gen_app->add_option("-l", gen_params.locale_dir_path, "Path to the locale file directory.")->capture_default_str();
	gen_app->add_option("-s,--seed", gen_params.seed, "Override the generation seed.");
	/* --- */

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

	WorldGenerator gen;
	auto config_source = WorldgenConfigSource::open(gen_params.genfile_path);
	if (not config_source)
	{
		proc.errln("world: {}", config_source.error());
		co_return 1;
	}

	auto config = (*config_source)->load();
	if (not config)
	{
		proc.errln("world: {}", config.error());
		co_return 1;
	}

	if (gen_params.seed != 0)
	{
		config->seed = gen_params.seed;
	}

	gen.set_config(std::move(*config));

	std::error_code locale_dir_error;
	std::vector<std::filesystem::path> locale_paths;

	if (not std::filesystem::is_directory(gen_params.locale_dir_path, locale_dir_error))
	{
		proc.errln("world: locale directory '{}' is unavailable: {}",
			gen_params.locale_dir_path.string(),
			locale_dir_error ? locale_dir_error.message() : "not a directory");
		co_return 1;
	}

	for (const auto& entry : std::filesystem::directory_iterator(gen_params.locale_dir_path, locale_dir_error))
	{
		if (locale_dir_error)
			break;
		if (entry.is_regular_file() && entry.path().extension() == ".json")
			locale_paths.emplace_back(entry.path());
	}

	if (locale_dir_error)
	{
		proc.errln("world: failed to enumerate locale directory '{}': {}",
			gen_params.locale_dir_path.string(), locale_dir_error.message());
		co_return 1;
	}

	std::ranges::sort(locale_paths);

	std::size_t locale_count = 0;
	for (const auto& locale_path : locale_paths)
	{
		auto locale_source = LocaleConfigSource::open(locale_path);
		if (not locale_source)
		{
			proc.errln("world: {}", locale_source.error());
			continue;
		}

		auto locale = (*locale_source)->load();
		if (not locale)
		{
			proc.errln("world: {}", locale.error());
			continue;
		}

		gen.add_locale(std::move(*locale));
		++locale_count;
	}
	
	proc.putln("world: loaded {} locale spec(s).", locale_count);

	auto data = std::make_unique<WorldData>();

	gen.setup();
	gen.generate(*data.get()); 

	co_return 0;
}
