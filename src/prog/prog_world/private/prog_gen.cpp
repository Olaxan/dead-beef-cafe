#include "prog_world.h"

#include "proc.h"
#include "world.h"
#include "host_utils.h"
#include "os.h"

#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/screen.hpp>
#include <ftxui/component/app.hpp>             	// for Component, App
#include <ftxui/component/captured_mouse.hpp>  	// for ftxui
#include <ftxui/component/component.hpp>  		// for Slider, Checkbox, Vertical, Renderer, Button, Input, Menu, Radiobox, Toggle
#include <ftxui/component/component_base.hpp>  	// for ComponentBase
#include <ftxui/dom/elements.hpp>  				// for separator, operator|, Element, size, xflex, text, WIDTH, hbox, vbox, EQUAL, border, GREATER_THAN

#include "gen_params_generated.h"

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


ProcessTask Programs::CmdGen(Proc& proc, std::vector<std::string> args)
{
	proc.putln("Not implemented.");
	co_return 1;
}
