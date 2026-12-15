#include "dbc.h"
#include "dbc_win.h"
#include "msg_queue.h"
#include "world.h"
#include "host.h"
#include "os.h"
#include "msg_queue.h"
#include "host_utils.h"
#include "uid64.h"

#include "prog_basic.h"
#include "prog_net.h"
#include "prog_world.h"
#include "prog_lua.h"
#include "prog_sys.h"
#include "prog_shell.h"
#include "prog_edit.h"

#include "proto/query.pb.h"
#include "proto/reply.pb.h"
#include "google/protobuf/util/delimited_message_util.h"

#include "soloud_impl.h"

#include "datasource_flatbuf.h"
#include "datasource_program.h"

#include "hostconfig_json.h"

#include <cstdlib>
#include <deque>
#include <iostream>
#include <thread>
#include <string>
#include <print>
#include <algorithm>

#include <asio.hpp>


com::ScreenData* get_screen_data()
{
	DbcWin::TermInfo info = DbcWin::get_term_info();
	com::ScreenData* screen = new com::ScreenData();
	screen->set_size_x(info.width);
	screen->set_size_y(info.height);

	return screen;
}

int main(int argc, char* argv[])
{

	if (DbcWin::enable_raw_mode() == false)
	{
		std::println("Warning: Failed to configure raw terminal mode. The game will exit.");
		return 1;
	}
	
	if (DbcWin::enable_vtt_mode() == false)
	{
		std::println("Warning: Failed to configure virtual terminal mode. The app might not work as intended.");
	}
	
	if (DbcWin::enable_utf8_mode() == false)
	{
		std::println("Warning: Failed to configure utf-8 terminal mode. The app might not work as intended.");
	}

	if (DbcWin::disable_sigterm() == false)
	{
		std::println("Warning: Failed to disable Control handlers. The app might not work as intended.");
	}

	auto audio = std::make_unique<SoloudAudio>();

	World our_world{WorldExts{
		.audio_impl = audio.get()
	}};

	our_world.create_world();

	auto&& archive = our_world.get_archive();

	/* Create basic datasource*/
	std::ignore = DatasourceFlatbuf::open("assets/data.pack")
	.and_then([&archive](auto&& ptr) -> std::expected<Uid64, std::error_code>
	{
		return archive.add_datasource<std::string_view>(ptr);
	})
	.or_else([](std::error_code err) -> std::expected<Uid64, std::error_code>
	{
		std::println("Failed to install datapack: {}.", err.message());
		return std::unexpected{err};
	});

	/* Create programs datasource */
	std::vector<std::pair<std::string, ProcessFn>> all_programs = 
	{
		{"shutdown", Programs::CmdShutdown},
		{"boot", Programs::CmdBoot },
		{"sudo", Programs::CmdSudo},
		{"login", Programs::CmdLogin},
		{"useradd", Programs::CmdUserAdd},
		{"groupadd", Programs::CmdGroupAdd},
		{"proc", Programs::CmdProc},
		{"wait", Programs::CmdWait},
		{"shell", Programs::Shell::CmdShell},
		{"ls", Programs::CmdList},
		{"mkdir", Programs::CmdMakeDir},
		{"touch", Programs::CmdTouch},
		{"open", Programs::CmdOpenFile},
		{"echo", Programs::CmdEcho},
		{"rm", Programs::CmdRemoveFile},
		{"cat", Programs::CmdCat},
		{"ping", Programs::CmdPing},
		{"ifconfig", Programs::CmdIfConfig},
		{"nmap", Programs::CmdNetMap},
		{"ssh", Programs::CmdSshServer},
		{"slogin", Programs::CmdSshClient},
		{"kill", Programs::CmdKill},
		{"crypto", Programs::CmdCrypto},
		{"count", Programs::CmdCount},
		{"snake", Programs::CmdSnake},
		{"dogs", Programs::CmdDogs},
		{"edit", Programs::Editor::CmdEdit},
		{"radio", Programs::CmdRadio},
		{"speak", Programs::CmdSpeak},
		{"uwu", Programs::CmdUwu},
		{"markdown", Programs::CmdMarkdown},
		{"join", Programs::CmdDbcClient},
		{"host", Programs::CmdDbcServer},
		{"save", Programs::CmdSave},
		{"load", Programs::CmdLoad},
		{"gen", Programs::CmdGen},
		{"arget", Programs::CmdArchive},
		{"lua", Programs::CmdLua},
		{"netrx", Programs::SrvNetRx},
		{"nettx", Programs::SrvNetTx}
	};

	auto src_progs = std::make_shared<DatasourcePrograms>("Programs");

	for (auto [tag, fn] : all_programs)
	{
		src_progs->add_program(tag, std::move(fn), {tag});
	}

	archive.add_datasource<ProcessFn>(src_progs);

	our_world.init_world();

	Host* client = HostUtils::create_host<OS>(our_world, "Client");
	Host* remote = HostUtils::create_host<OS>(our_world, "Remote");

	our_world.prepare_hosts();

	Internet& internet = our_world.get_internet();

	std::ignore = DBC::JsonHostConfigurator::open(archive, "assets/machine/gateway.json")
	.and_then([&](auto&& ptr) -> DBC::JsonHostConfigurator::OpenRetVal
	{
		ptr->configure(client);
		ptr->configure(remote);
		return ptr;
	})
	.or_else([&](std::string err) -> DBC::JsonHostConfigurator::OpenRetVal
	{
		std::println("Failed to configure client: {}", err);
		return std::unexpected{err};
	});

	OS& client_os = client->get_os();
	OS& remote_os = remote->get_os();

	FileSystem* client_fs = client_os.get_filesystem();
	FileSystem* remote_fs = remote_os.get_filesystem();

	NetManager* client_net_mgr = client_os.get_network_manager();
	NetManager* remote_net_mgr = remote_os.get_network_manager();

	client_net_mgr->set_primary_ip("dead::");
	remote_net_mgr->set_primary_ip("beef::");
	
	Address6 local_addr = client_net_mgr->get_primary_ip();
	Address6 remote_addr = remote_net_mgr->get_primary_ip();

	client_net_mgr->add_route(Address6{}, 0, remote_addr, RouteType::Static);
	remote_net_mgr->add_route(Address6{}, 0, local_addr, RouteType::Static);

	internet.link(client_net_mgr->get_mac(), remote_net_mgr->get_mac());

	our_world.launch();
	
	auto queue_ptr = std::make_shared<MessageQueue<std::string>>();

	WriterFn local_writer = [](Proc&, WriteInput str)
	{
		if (not str)
			return;

		std::cout << *str;
	};

	ReaderFn local_reader = [q = queue_ptr](Proc&) -> Task<ReadResult>
	{
		co_return (co_await q->async_pop());
	};

	int32_t shell_pid{-1};
	InvokeFn local_invoke = [&shell_pid](Proc* proc) 
	{
		shell_pid = proc->get_pid();
	};

	client_os.run_process(Programs::Shell::CmdShell, {"shell"}, OS::CreateProcessParams
	{
		.invoke = std::move(local_invoke),
		.writer = std::move(local_writer),
		.reader = std::move(local_reader),
	});

	client_os.start_os();
	remote_os.start_os();

	while (client_os.process_is_running(shell_pid))
	{
		if (DbcWin::consume_ctrl_c())
		{
			queue_ptr->push("\x03");
			continue;
		}

		if (DbcWin::wait_skip())
			continue;

		std::wstring wide_in = DbcWin::read_console_input_w();
		std::string utf8_in = DbcWin::utf16_to_utf8(wide_in);

		com::CommandQuery query;
		query.set_command(utf8_in);

		com::ScreenData* screen = get_screen_data();
		query.set_allocated_screen_data(screen);
		
		std::string str;
		if (query.SerializeToString(&str))
			queue_ptr->push(std::move(str));

	}

	std::println("\n{}", (
		TermUtils::text("Lost connection to gateway.") 
		| TermUtils::foreground(TermColor::BrightRed)
		| TermUtils::blink_fast()
		).str()
	);

	our_world.stop();
	our_world.deinit_world();

	std::println("Press any key to exit...");
	DbcWin::read_console_input_w();

	return 0;
}