#include "llc_file_send.h"
#include "llc_app_impl.h"
#include "llc_chrono.h"
#include "llc_parse.h"
#include "llc_runtime.h"

using namespace ::llc_file_send;

stct SApplication {
	::llc::SRuntimeValues & RuntimeValues;
	::llc::SClient Client = {};
	SFileTreeSend Transfer = {};
	::llc::vcst_t Host = {};
	::llc::vcst_t Port = {};

	SApplication(::llc::SRuntimeValues & runtimeValues) : RuntimeValues(runtimeValues) {}
};

static ::llc::err_t fileSendReadIntegerOption(cnst ::llc::SCommandLineArgs & args, ::llc::vcst_t key, ::llc::u3_t minimum, ::llc::u3_t maximum, ::llc::u3_t & output) {
	cnst ::llc::err_t index = ::llc::argsOptionIndex(args, key);
	if(index < 0)
		rtrn 0;
	cnst ::llc::vcst_t text = args.Options[(::llc::u2_t)index].Val;
	::llc::u3_t value = {};
	cnst ::llc::err_t digits = ::llc::parseIntegerDecimal(text, value);
	if(digits != (::llc::err_t)text.size() || value < minimum || value > maximum) {
		warning_printf("Invalid -%.*s value: '%.*s'.", LLC_VIEW_ARGS(key), LLC_VIEW_ARGS(text));
		rtrn -1;
	}
	output = value;
	rtrn 0;
}

static ::llc::err_t fileSendReadBoolOption(cnst ::llc::SCommandLineArgs & args, ::llc::vcst_t key, ::llc::b8_t & output) {
	cnst ::llc::err_t index = ::llc::argsOptionIndex(args, key);
	if(index < 0)
		rtrn 0;
	cnst ::llc::vcst_t text = args.Options[(::llc::u2_t)index].Val;
	if(!text.size() || text == "1" || text == "true" || text == "on") {
		output = true;
		rtrn 0;
	}
	if(text == "0" || text == "false" || text == "off") {
		output = false;
		rtrn 0;
	}
	warning_printf("Invalid -%.*s value: '%.*s'. Use 0 or 1.", LLC_VIEW_ARGS(key), LLC_VIEW_ARGS(text));
	rtrn -1;
}

static ::llc::err_t fileSendReadOptions(cnst ::llc::SCommandLineArgs & args, SFileSendOptions & options) {
	::llc::u3_t value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "chunk-size", 1, ::llc::UDP_PAYLOAD_SIZE_LIMIT - 1024U, value));
	if(value)
		options.ChunkSize = (::llc::u2_t)value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "ranges-per-tick", 1, 0xFFFFFFFFU, value));
	if(value)
		options.RangesPerTick = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "retry-count", 0, 0xFFU, value));
	if(value || 0 <= ::llc::argsOptionIndex(args, "retry-count"))
		options.RetryCount = (::llc::u0_t)value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "batch-bytes", 1, 0xFFFFFFFFU, value));
	if(value)
		options.BatchBytes = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "max-batch-files", 1, 0xFFFFFFFFU, value));
	if(value)
		options.MaxBatchFiles = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "max-in-flight", 2, 0xFFFFFFFFU, value));
	if(value)
		options.MaxInFlightMessages = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "max-rounds", 1, 0xFFFFFFFFU, value));
	if(value)
		options.MaxRounds = (::llc::u2_t)value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "max-wait-ticks", 1, 0xFFFFFFFFU, value));
	if(value)
		options.MaxWaitTicks = (::llc::u2_t)value;
	if_fail_fe(fileSendReadBoolOption(args, "encrypt", options.Encrypt));
	if_fail_fe(fileSendReadBoolOption(args, "compress", options.Compress));
	rtrn 0;
}

::llc::err_t setup(SApplication & app) {
	cnst ::llc::SCommandLineArgs & args = app.RuntimeValues.EntryPointArgs;
	::llc::aobj<::llc::vcst_t> sendValues;
	if_fail_fe(::llc::argsOptionValues(args, "send", sendValues));
	if(sendValues.size() < 1 || sendValues.size() > 3 || args.Positionals.size()) {
		warning_printf("Usage: %.*s -send <file-or-folder> [host] [port] [-chunk-size N] [-ranges-per-tick N] [-retry-count N] [-encrypt 0|1] [-compress 0|1]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	if_fail_fe(fileSendReadOptions(args, app.Transfer.Options));
	cnst ::llc::vcst_t sourcePath = sendValues[0];
	app.Host = sendValues.size() > 1 ? sendValues[1] : ::llc::vcst_t{"192.168.1.5"};
	app.Port = sendValues.size() > 2 ? sendValues[2] : ::llc::vcst_t{"9865"};
	if_fail_fe(::llc::tcpipInitialize());
	if_fail_fe(::llc::tcpipAddress(app.Host, app.Port, app.Client.SocketClient.AddressConnect));
	if_fail_fe(::llc::clientConnect(app.Client.SocketClient));
	if_fail_fe(fileSendTreeStart(app.Transfer, sourcePath));
	rtrn 0;
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE)
		rtrn -1;
	if_fail_fe(fileSendTreeUpdate(app.Transfer, app.Client));
	if(app.Transfer.Finished) {
		always_printf("Verified %" LLC_FMT_U3 " bytes in %" LLC_FMT_U3 " files and %" LLC_FMT_U3 " directories by remote range hashes.", app.Transfer.SourceBytes, app.Transfer.FileCount, app.Transfer.DirectoryCount);
		rtrn ::llc::APPLICATION_STATE_EXIT;
	}
	::llc::sleep(1);
	rtrn 0;
}

::llc::err_t draw(SApplication &) {
	rtrn 0;
}

::llc::err_t cleanup(SApplication & app) {
	::llc::err_t result = 0;
	if(app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE)
		result = ::llc::clientDisconnect(app.Client.SocketClient);
	cnst ::llc::err_t shutdownResult = ::llc::tcpipShutdown();
	if(!::llc::failed(result))
		result = shutdownResult;
	rtrn result;
}

LLC_DEFINE_APP_MODULE_INTERFACE(SApplication, "LLC File Send")

sttc ::llc::err_t file_send_entry_point(::llc::SRuntimeValues & runtimeValues) {
	SApplication app{runtimeValues};
	::llc::err_t result = setup(app);
	if(::llc::failed(result))
		rtrn result;
	while(0 == result)
		result = update(app, false);
	cnst ::llc::err_t cleanupResult = cleanup(app);
	if(::llc::failed(result))
		rtrn result;
	if(::llc::failed(cleanupResult))
		rtrn cleanupResult;
	rtrn result == ::llc::APPLICATION_STATE_EXIT ? 0 : -1;
}

LLC_OS_ENTRY_POINT(::file_send_entry_point)
