#include "prog_world.h"

#include "proc.h"
#include "world.h"
#include "host_utils.h"
#include "os.h"
#include "os_basic.h"
#include "core/worldgen.h"

#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/screen.hpp>
#include <ftxui/component/app.hpp>             // for Component, App
#include <ftxui/component/captured_mouse.hpp>  // for ftxui
#include <ftxui/component/component.hpp>  // for Slider, Checkbox, Vertical, Renderer, Button, Input, Menu, Radiobox, Toggle
#include <ftxui/component/component_base.hpp>  // for ComponentBase
#include <ftxui/dom/elements.hpp>  // for separator, operator|, Element, size, xflex, text, WIDTH, hbox, vbox, EQUAL, border, GREATER_THAN

#include "world_data.h"

#include "CLI/CLI.hpp"
#include "ftxui_host.h"

#include <flatbuffers/idl.h>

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

#include <iso646.h>

//using namespace DBC::World;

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
	} gen_params{};
	
	gen_app->add_option("-f", gen_params.genfile_path, "Path to the generation params file.")->capture_default_str();
	gen_app->add_option("-l", gen_params.locale_dir_path, "Path to the locale file directory.")->capture_default_str();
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

	auto data = std::make_unique<WorldData>();

	WorldGenerator gen;
	gen.mock();
	gen.setup();
	gen.generate(*data.get()); 

	co_return 0;
}
