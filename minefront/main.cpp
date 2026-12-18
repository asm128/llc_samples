#include "llc_string_compose.h"
#include "llc_cgi_app_impl_v2.h"
#include "llc_socket_client.h"
#include "llc_connection.h"
#include "llc_ptr_obj.h"
#include "llc_chrono.h"
#include "llc_http_client.h"
#include "llc_json_expression.h"
#include "llc_parse.h"
#include "llc_base64.h"
#include "llc_tcpip.h"
#include "llc_keyval_view.h"

LLC_USING_TYPEINT();

static	const ::llc::view_const_string			STR_RESPONSE_METHOD_INVALID		= "{ \"status\" : 403, \"description\" :\"Forbidden - Available method/command combinations are: \n- GET / Start, \n- GET/POST / Continue, \n- GET/POST / Step, \n- GET/POST / Flag, \n- GET/POST / Wipe, \n- GET/POST / Hold.\" }\r\n";

LLC_OS_ENTRY_POINT(::llc::cgiMain);

static const ::llc::view_const_string			javaScriptCode					= {
"\n	function cellClick(idCell) {"
"\n	    var cell = document.getElementById(idCell);"
"\n	    if(cell.value == '')"
"\n			cell.style.backgroundColor = 'orange';"
"\n	    else if(cell.value == '!' || cell.value == '?')"
"\n			cell.style.backgroundColor = 'orange';"
"\n	    else"
"\n			cell.style.backgroundColor = 'white';"
"\n	}"
"\n	function cellOut(idCell) {"
"\n	    var cell = document.getElementById(idCell);"
"\n	    if(cell.value == '') "
"\n			cell.style.backgroundColor = 'lightgray';"
"\n	    else if(cell.value == '!' || cell.value == '?') "
"\n			cell.style.backgroundColor = 'lightgray';"
"\n	    else"
"\n			cell.style.backgroundColor = 'white';"
"\n	}"
"\n	function cellOver(idCell) {"
"\n	    var cell = document.getElementById(idCell);"
"\n	    cell.style.backgroundColor = 'yellow';"
"\n	}"
"\n	function easy() {"
"\n	    var mfront_height = document.getElementById('mfront_height');"
"\n	    var mfront_width  = document.getElementById('mfront_width');"
"\n	    var mfront_mines  = document.getElementById('mfront_mines');"
"\n	    mfront_height .value = '9';"
"\n	    mfront_width  .value = '9';"
"\n	    mfront_mines  .value = '10';"
"\n	}"
"\n	function medium(idCell) {"
"\n	    var mfront_height = document.getElementById('mfront_height');"
"\n	    var mfront_width  = document.getElementById('mfront_width');"
"\n	    var mfront_mines  = document.getElementById('mfront_mines');"
"\n	    mfront_height .value = '16';"
"\n	    mfront_width  .value = '16';"
"\n	    mfront_mines  .value = '40';"
"\n	}"
"\n	function hard(idCell) {"
"\n	    var mfront_height = document.getElementById('mfront_height');"
"\n	    var mfront_width  = document.getElementById('mfront_width');"
"\n	    var mfront_mines  = document.getElementById('mfront_mines');"
"\n	    mfront_height .value = '24';"
"\n	    mfront_width  .value = '24';"
"\n	    mfront_mines  .value = '99';"
"\n	}"
"\n	function cellFlag(idCell) {"
"\n	    var cell	= document.getElementById(idCell);"
"\n	    var actn	= document.getElementById(idCell + '_name');"
"\n	    if(cell.value == '!')"
"\n			actn.value	= 'hold';"
"\n	    else if(cell.value == '?')"
"\n			actn.value	= 'hold';"
"\n		else"
"\n			actn.value	= 'flag';"
"\n	}"
};


static	int											cgiRelay			(const ::llc::SCGIRuntimeValues & runtimeValues, ::llc::SIPv4End & backendAddress, ::llc::array_pod<sc_t> & output)										{
	::llc::array_pod<sc_t>								environmentBlock		= {};
	{	// Prepare CGI environment and request content packet to send to the service.
		if_fail_fef(::llc::environmentBlock(environmentBlock, runtimeValues.RuntimeValues.EntryPointArgs.Environment), "%s", "Failed");
		environmentBlock.append(runtimeValues.Content.Body.begin(), runtimeValues.Content.Body.size());
		environmentBlock.push_back(0);
	}
	{	// Connect the client to the service.
		::llc::SSocketClient										bestClient				= {};
		{	// setup and connect
			bestClient.AddressConnect							= backendAddress;
			if_fail_fef(::llc::clientConnect(bestClient), "%s", "error");
		}
		::llc::array_pod<sc_t>								responseRemote;
		{	// Send the request data to the connected service.
			if_true_fef(bestClient.Connection.State != ::llc::CONNECTION_STATE_IDLE, "%s", "Failed to connect to server.");
			if_fail_fef(::llc::connectionPushData(bestClient.Connection, bestClient.Connection.Queue, environmentBlock.as<::llc::u0_c>(), true, true), "%s", "error");	// Enqueue the packet
			while(bestClient.Connection.State != ::llc::CONNECTION_STATE_DISCONNECTED) {	// Loop until we ge the response or the client disconnects
				if_fail_fef(::llc::clientUpdate(bestClient), "%s", "error");
				::llc::aobj<::llc::po<::llc::SMessage>>	received;
				{	// pick up messages for later processing
					::llc::lock_guard												lockRecv					(bestClient.Connection.Queue.MutexReceive);
					received													= bestClient.Connection.Queue.Received;
					bestClient.Connection.Queue.Received.clear();
				}
				if(received.size()) {	// Response has been received. Break loop.
					responseRemote												= {(sc_t*)received[0]->Payload.begin(), received[0]->Payload.size()};
					break;
				}
			}
		}
		//info_printf("Remote CGI answer: %s.", responseRemote.begin());
		if_fail_fef(::llc::clientDisconnect(bestClient), "%s", "error");
		output											= responseRemote;
	}
	return 0;
}

::llc::err_t									llc_cgi_generate_output			(::llc::SCGIRuntimeValues & runtimeValues, ::llc::string & output)	{
	::srand((uint32_t)::llc::timeCurrentInUs());

	::llc::SHTTPAPIRequest								requestReceived					= {};
	bool												isCGIEnviron					= ::llc::httpRequestInit(requestReceived, runtimeValues, true);
	::llc::aobj<::llc::kv<::llc::vcst_t>>			environViews;
	const ::llc::view<const ::llc::kv<::llc::vcst_t>>	queryStringKeyVals = requestReceived.QueryStringKeyVals;
	if (isCGIEnviron) {
		const ::llc::vcst_t						allowedMethods	[]				=
			{ ::llc::vcst_t{"GET"}
			, ::llc::vcst_t{"POST"}
			};
		environViews = runtimeValues.RuntimeValues.EntryPointArgs.Environment;
		if(-1 == ::llc::keyValVerify(environViews, ::llc::vcst_t{"REQUEST_METHOD"}, allowedMethods)) {
			if_fail_fef(::llc::append_string(output, "Content-type: application/json\r\nCache-Control: no-cache\r\n"), "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, "\r\n")								, "%s", "Out of memory?");
			if_fail_fef(output.append(STR_RESPONSE_METHOD_INVALID), "%s", "Out of memory?");
			return 1;
		}
	}

	if_fail_fef(::llc::append_string(output, "Content-type: text/html\r\nCache-Control: no-cache\r\n")	, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "\r\n")							, "%s", "Out of memory?");
	const ::llc::vcst_t						page_title					= "MineFront";
	if_fail_fef(::llc::append_string(output, "<html>")						, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, " <head>")						, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, " <title>")						, "%s", "Out of memory?");
	if_fail_fef(output.append(page_title)							, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "</title>")						, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, " <script>")					, "%s", "Out of memory?");
	if_fail_fef(output.append(::llc::vcst_t{javaScriptCode})			, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "</script>")					, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "</head>")						, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, " <body>")						, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, " <table>")						, "%s", "Out of memory?");
	::llc::SJSONFile						config						= {};
	const char								configFileName	[]			= "./minefront.json";
	if_fail_fef(::llc::jsonFileRead(config, configFileName), "Failed to load configuration file: %s.", configFileName);

	::llc::view_const_string				minefrontDomain				= {};
	::llc::view_const_string				minefrontPath				= {};
	if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"minefront.http_domain"	}, config.Reader, 0, minefrontDomain	), "Backend address not found in config file: %s.", configFileName);
	if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"minefront.http_path"	}, config.Reader, 0, minefrontPath	), "Backend address not found in config file: %s.", configFileName);
	::llc::array_pod<sc_t>				strHttpPath					= minefrontDomain;
	strHttpPath.append(minefrontPath);
	strHttpPath.push_back(0);

	if(0 == requestReceived.QueryString.size() || requestReceived.QueryStringKeyVals.size() < 3) { // Just print the main form.
		if_fail_fef(::llc::append_string(output, " <tr>")						, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, " <td>")						, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "<form method=\"GET\" action=\"http://")	, "%s", "Out of memory?");
		if_fail_fef(output.append(strHttpPath.begin(), strHttpPath.size()-1), "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "/start\">")					, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, " <table>")						, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "<tr><td>width	</td><td><input style=\"width:64px;\" type=\"number\" id=\"mfront_width\"	name=\"width\"	min=4 max=100	value=32 /></td><td><input style=\"width:120px;\" type=\"button\" value=\"easy\"	onclick=\"easy();	/*submit();*/\" /></td></tr>"), "%s", "Out of memory?");	//
		if_fail_fef(::llc::append_string(output, "<tr><td>height	</td><td><input style=\"width:64px;\" type=\"number\" id=\"mfront_height\"	name=\"height\"	min=4 max=100	value=32 /></td><td><input style=\"width:120px;\" type=\"button\" value=\"medium\"	onclick=\"medium(); /*submit();*/\" /></td></tr>"), "%s", "Out of memory?");	//
		if_fail_fef(::llc::append_string(output, "<tr><td>mines	</td><td><input style=\"width:64px;\" type=\"number\" id=\"mfront_mines\"	name=\"mines\"	min=4 max=5000	value=64 /></td><td><input style=\"width:120px;\" type=\"button\" value=\"hard\"	onclick=\"hard();	/*submit();*/\" /></td></tr>"), "%s", "Out of memory?");	//
		if_fail_fef(::llc::append_string(output, "<tr><td colspan=2><input style=\"width:100%;\" type=\"submit\" value=\"Start game!\"/></td></tr>"), "%s", "Out of memory?");	//
		if_fail_fef(::llc::append_string(output, " </table>")					, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "</form>")						, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "</td>")						, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "</tr>")						, "%s", "Out of memory?");
	}
	else {
		::llc::n2<uint32_t>				boardMetrics				= {10, 10};
		::llc::view_const_string				idGame						= {};
		uint32_t									boardWidth						= 10;
		uint32_t									boardHeight						= 10;
		::llc::view_const_string				strMines						= {};
		::llc::find(::llc::vcst_t{"game_id"}, queryStringKeyVals, idGame);

		::llc::view_const_string				httpPath					= {};
		if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"mineback.http_path"}, config.Reader, 0, httpPath), "Backend address not found in config file: %s.", configFileName);
		{
			::llc::SIPv4End							backendAddress				= {};
			::llc::view_const_string				udpLanIpString				= {};
			::llc::view_const_string				udpLanPortString			= {};
			::llc::err_t							indexNodeUdpLanIp			= ::llc::jsonExpressionResolve(::llc::vcst_t{"mineback.udp_lan_address"}, config.Reader, 0, udpLanIpString	);
			::llc::err_t							indexNodeUdpLanPort			= ::llc::jsonExpressionResolve(::llc::vcst_t{"mineback.udp_lan_port"	}, config.Reader, 0, udpLanPortString);
			if(::llc::failed(indexNodeUdpLanIp)) warning_printf("Backend address not found in config file: %s.", configFileName);
			if(::llc::failed(indexNodeUdpLanPort)) warning_printf("Backend port not found in config file: %s.", configFileName);
			if(0 <= indexNodeUdpLanIp) {
			::llc::tcpipInitialize();
			if_fail_fef(::llc::tcpipAddress(udpLanIpString, udpLanPortString, backendAddress), "%s", "Cannot resolve host.");
			}
			else {
				::llc::view_const_string				backendIpString				= {};
				::llc::view_const_string				backendPortString			= {};
				if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"mineback.http_domain"	}, config.Reader, 0, backendIpString), "Backend address not found in config file: %s.", configFileName);
				if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"mineback.http_port"		}, config.Reader, 0, backendPortString), "Backend address not found in config file: %s.", configFileName);
				if_fail_fef(::llc::tcpipAddress(backendIpString, backendPortString, backendAddress), "%s", "Cannot resolve host.");
			}
			::llc::string						backendResponse				= {};
			::llc::view_const_string				responseBody				= {};
			::llc::SJSONReader						jsonResponse;
			if(0 <= indexNodeUdpLanIp) {
				int8_t									attempts					= 5;
				while((--attempts) > 0) {
					backendResponse.clear();
					jsonResponse						= {};
					::cgiRelay(runtimeValues, backendAddress, backendResponse);
					::llc::err_t				offsetBody = ::llc::vcst_t{backendResponse.begin(), backendResponse.size()}.find(::llc::vcst_t{"\r\n\r\n"});
					if(0 > offsetBody) {
							offsetBody							= ::llc::vcst_t{backendResponse.begin(), backendResponse.size()}.find(::llc::vcst_t{"\r\r\n\r\r\n"});
						if(0 > offsetBody)
							offsetBody							= 0;
						else
							offsetBody							+= 6;
					}
					else
						offsetBody							+= 4;
					responseBody						= {&backendResponse[offsetBody], backendResponse.size() - offsetBody};
					if(::llc::failed(::llc::readerRead(jsonResponse.Reader, responseBody, ::llc::jsonReaderRulesSet(jsonResponse.Reader), (::llc::u1_t)::llc::JSON_PARSE_LLC))) {
						if(attempts == 0) {
							output							= ::llc::vcst_t{"Content-type: text/html\r\nCache-Control: no-cache\r\n\r\n <html><body>Failed to parse JSON response from backend service."};
							::llc::append_string(output, "<code>");
							::llc::append_string(output, {backendResponse.begin(), (uint32_t)-1});
							::llc::append_string(output, "</code>");
							::llc::append_string(output, "</body></html>");
							return -1;
						}
					}
					else
						break;

				}
			} else {
				::llc::array_pod<sc_t>					temp					= httpPath;
				if(idGame.size()) {
					::llc::view_const_string				actionName				= {};
					::llc::view_const_string				actionX					= {};
					::llc::view_const_string				actionY					= {};
					::llc::find(::llc::vcst_t{"x"		}, queryStringKeyVals, actionX			);
					::llc::find(::llc::vcst_t{"y"		}, queryStringKeyVals, actionY			);
					::llc::find(::llc::vcst_t{"name"	}, queryStringKeyVals, actionName	);
					if_fail_fef(::llc::append_string(temp, "/action?x=")	, "%s", "Out of memory?");
					if_fail_fef(temp.append(actionX)				, "%s", "Out of memory?");
					if_fail_fef(::llc::append_string(temp, "&y=")		, "%s", "Out of memory?");
					if_fail_fef(temp.append(actionY)				, "%s", "Out of memory?");
					if_fail_fef(::llc::append_string(temp, "&name=")		, "%s", "Out of memory?");
					if_fail_fef(temp.append(actionName)			, "%s", "Out of memory?");
					if_fail_fef(::llc::append_string(temp, "&game_id=")	, "%s", "Out of memory?");
					if_fail_fef(temp.append(idGame)				, "%s", "Out of memory?");
					const ::llc::vcst_t requestPath = {temp.begin(), temp.size()};
					if_fail_fef(::llc::httpClientRequest(backendAddress, ::llc::HTTP_METHOD_GET, minefrontDomain, requestPath, "", "", backendResponse), "%s", "Cannot connect to backend service.");
				}
				else {
					::llc::view_const_string				boardWidthRequest				= {};
					::llc::view_const_string				boardHeightRequest				= {};
					::llc::view_const_string				boardMines					= {};
					::llc::find(::llc::vcst_t{"width"	}, queryStringKeyVals, boardWidthRequest	);
					::llc::find(::llc::vcst_t{"height"	}, queryStringKeyVals, boardHeightRequest	);
					::llc::find(::llc::vcst_t{"mines"	}, queryStringKeyVals, boardMines	);
					if_fail_fef(::llc::append_string(temp, "/start?width=")	, "%s", "Out of memory?");
					if_fail_fef(temp.append(boardWidthRequest)				, "%s", "Out of memory?");
					if_fail_fef(::llc::append_string(temp, "&height=")		, "%s", "Out of memory?");
					if_fail_fef(temp.append(boardHeightRequest)				, "%s", "Out of memory?");
					if_fail_fef(::llc::append_string(temp, "&mines=")		, "%s", "Out of memory?");
					if_fail_fef(temp.append(boardMines)				, "%s", "Out of memory?");
					const ::llc::vcst_t requestPath = {temp.begin(), temp.size()};
					if_fail_fef(::llc::httpClientRequest(backendAddress, ::llc::HTTP_METHOD_GET, minefrontDomain, requestPath, "", "", backendResponse), "%s", "Cannot connect to backend service.");
				}
				responseBody			= {backendResponse.begin(), backendResponse.size()};
				if(::llc::failed(::llc::readerRead(jsonResponse.Reader, responseBody, ::llc::jsonReaderRulesSet(jsonResponse.Reader), (::llc::u1_t)::llc::JSON_PARSE_LLC))) {
					output							= ::llc::view_const_string{"Content-type: text/html\r\nCache-Control: no-cache\r\n\r\n <html><body>Failed to parse JSON response from backend service.</body>"};
					::llc::append_string(output, "<code>");
					output.append(::llc::view_const_string{backendResponse.begin(), (uint32_t)-1});
					::llc::append_string(output, "</code>");
					::llc::append_string(output, "</html>");
					return -1;
				}
			}
			::llc::tcpipShutdown();
			if(0 == idGame.size())
				if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"game_id"}, jsonResponse, 0, idGame), "%s", "time_elapsed not found in backend response.");

			::llc::view_const_string			strBoard					= {};
			::llc::err_t						boardNode					= ::llc::jsonExpressionResolve(::llc::vcst_t{"board"}, jsonResponse, 0, strBoard);
			if_fail_fef(boardNode, "%s", "time_elapsed not found in backend response.");

									boardHeight					= (uint32_t)::llc::jsonArraySize(*jsonResponse[boardNode]);
									boardWidth					= (uint32_t)::llc::jsonArraySize(*jsonResponse[::llc::jsonArrayValueGet(*jsonResponse[boardNode], 0)]);

			::llc::view_const_string			strTimeElapsed				= {};
			if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"time_elapsed"}, jsonResponse, 0, strTimeElapsed), "%s", "time_elapsed not found in backend response.");
			::llc::view_const_string			strWon						= {};
			if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"won"}, jsonResponse, 0, strWon), "%s", "time_elapsed not found in backend response.");
			if_fail_fef(::llc::jsonExpressionResolve(::llc::vcst_t{"mine_count"}, jsonResponse, 0, strMines), "%s", "time_elapsed not found in backend response.");

			if_fail_fef(::llc::append_string(output, " <tr>")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <td>Mines")			, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " </td>")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <td>")				, "%s", "Out of memory?");
			if_fail_fef(output.append(strMines)						, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " </td>")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <td>Elapsed time")	, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " </td>")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <td>")				, "%s", "Out of memory?");
			if_fail_fef(output.append(strTimeElapsed)				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " </td>")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <td>Won")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " </td>")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <td>")				, "%s", "Out of memory?");
			if_fail_fef(output.append(strWon)						, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " </td>")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " </tr>")				, "%s", "Out of memory?");

			//uint32_t							timeElapsed					= 0;
			//::llc::parseIntegerDecimal(strTimeElapsed, &timeElapsed);
			if_fail_fef(::llc::append_string(output, " <tr>")				, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <td colspan=6 style=\"text-align:center;\">")	, "%s", "Out of memory?");

			// -- Build the board
			if_fail_fef(::llc::append_string(output, "\n<table style=\"border-style:inset;border-color:lightgray;border-width:1px;\">"), "%s", "Out of memory?");
			char								tempCoord	[64]			= {};
			char								tempScript	[8192]			= {};
			::llc::array_pod<sc_t>			strGameId					= idGame;
			strGameId.push_back(0);
			::llc::array_pod<sc_t>			b64Encoded					= {};
			for(int32_t iRow = 0; iRow < (int32_t)boardHeight; ++iRow) {
				if_fail_fef(::llc::append_string(output, "\n<tr style=\"border-style:none;border-color:black;border-width:0px;\">"), "%s", "Out of memory?");
				const int32_t						rowNode						= ::llc::jsonArrayValueGet(*jsonResponse[boardNode], iRow);
				for(int32_t iColumn = 0; iColumn < (int32_t)boardWidth; ++iColumn) {
					if_fail_fef(::llc::append_string(output, "\n<td style=\"border-style:none;border-color:black;border-width:0px; width:16px; height:16px; text-align:center;padding:0px;\">"), "%s", "Out of memory?");
					const int32_t						cellNode					= ::llc::jsonArrayValueGet(*jsonResponse[rowNode], iColumn);
					sprintf_s(tempCoord, "%0.3u%0.3u", iColumn, iRow);
					::llc::base64EncodeFS(::llc::vcst_t{tempCoord}.as<::llc::u0_c>(), b64Encoded);
					b64Encoded.push_back(0);
					sprintf_s(tempScript, "\n<form style=\"padding:0px; margin:0px; width:16px; height:16px; \" method=\"GET\" action=\"http://%s/action\" >"
						"<input type=\"hidden\" id=\"%s_name\"		name=\"name\"		value=\"step\" >"
						"<input type=\"hidden\" id=\"%s_x\"			name=\"x\"			value=\"%u\" >"
						"<input type=\"hidden\" id=\"%s_x\"			name=\"y\"			value=\"%u\" >"
						"<input type=\"hidden\" id=\"%s_game_id\"	name=\"game_id\"	value=\"%s\" >"
						"<input type=\"submit\" id=\"%s\" oncontextmenu=\"cellFlag('%s');submit(); return false;\"  onclick=\"cellClick('%s')\" onmouseout=\"cellOut('%s')\" onmouseover=\"cellOver('%s')\" "
						, strHttpPath.begin()
						, b64Encoded.begin()
						, b64Encoded.begin(), iColumn
						, b64Encoded.begin(), iRow
						, b64Encoded.begin(), strGameId.begin()
						, b64Encoded.begin(), b64Encoded.begin(), b64Encoded.begin(), b64Encoded.begin(), b64Encoded.begin()
						);
					if_fail_fef(output.append(::llc::view_const_string{tempScript}), "%s", "Out of memory?");
					if('~' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"text-color:lightgray;border-style:outset;background-color:lightgray;border-width:1px; width:16px; height:16px; text-align:center;\" value=\""), "%s", "Out of memory?");
						}
					else if('!' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;text-color:lightgray;border-style:outset;background-color:lightgray;border-width:1px; width:16px; height:16px; text-align:center;color:red;\" value=\""), "%s", "Out of memory?");
						}
					else if('?' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;text-color:lightgray;border-style:outset;background-color:lightgray;border-width:1px; width:16px; height:16px; text-align:center;color:red;\" value=\""), "%s", "Out of memory?");
						}
					else if('1' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:blue;\" value=\""), "%s", "Out of memory?");
						}
					else if('2' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:green;\" value=\""), "%s", "Out of memory?");
						}
					else if('3' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:purple;\" value=\""), "%s", "Out of memory?");
						}
					else if('4' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:darkgray;\" value=\""), "%s", "Out of memory?");
						}
					else if('5' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:violet;\" value=\""), "%s", "Out of memory?");
						}
					else if('6' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:yellow;\" value=\""), "%s", "Out of memory?");
						}
					else if('7' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:magenta;\" value=\""), "%s", "Out of memory?");
						}
					else if('8' == jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:red;\" value=\""), "%s", "Out of memory?");
						}
					else {
						if_fail_fef(::llc::append_string(output, "style=\"font-weight:bold;border-style:none;background-color:white;border-width:1px; width:16px; height:16px; text-align:center;color:red;\" value=\""), "%s", "Out of memory?");
						}
					b64Encoded.clear();
					if('~' != jsonResponse.Reader.View[cellNode][0]) {
						if_fail_fef(output.append(jsonResponse.Reader.View[cellNode]), "%s", "Out of memory?");
						}
					if_fail_fef(::llc::append_string(output, "\" /></form>"), "%s", "Out of memory?");
					if_fail_fef(::llc::append_string(output, "\n</td>")	, "%s", "Out of memory?");
					//OutputDebugStringA(output.begin());
					//"/action?name=hold&x=0&y=0&game_id=MjAxLjIzNS4xMzEuMjMzX18xNTY0MzM1ODM5NDkyNDg5"
				}
				if_fail_fef(::llc::append_string(output, "\n</tr>")	, "%s", "Out of memory?");
			}
			if_fail_fef(::llc::append_string(output, "\n</table>")	, "%s", "Out of memory?");

			//output.append_string("\n<code style=\"white-space: pre-wrap;\">");
			//output.append(::llc::view_const_string{backendResponse.begin(), (uint32_t)-1});
			//output.append_string("\n</code>");

			if_fail_fef(::llc::append_string(output, "\n</td>")									, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, "\n</tr>")									, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <tr>")									, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, " <td colspan=4>")							, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "<form method=\"GET\" action=\"http://")	, "%s", "Out of memory?");
		if_fail_fef(output.append(strHttpPath.begin(), strHttpPath.size()-1), "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "/start\">")	, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, " <table>")		, "%s", "Out of memory?");
		char temp[8192];
		sprintf_s(temp, "<tr><td>width	</td><td><input style=\"width:64px;\" type=\"number\" id=\"mfront_width\" name=\"width\"	 min=4 max=100  value=%u /></td><td><input style=\"width:120px;\" type=\"button\" value=\"easy\"	onclick=\"easy();	\" /></td></tr>", boardWidth);
		if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");	//
		sprintf_s(temp, "<tr><td>height	</td><td><input style=\"width:64px;\" type=\"number\" id=\"mfront_height\" name=\"height\" min=4 max=100  value=%u /></td><td><input style=\"width:120px;\" type=\"button\" value=\"medium\"	onclick=\"medium(); \" /></td></tr>", boardHeight);
		if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");	//
		::llc::array_pod<sc_t> miness = strMines;
		miness.push_back(0);
		sprintf_s(temp, "<tr><td>mines	</td><td><input style=\"width:64px;\" type=\"number\" id=\"mfront_mines\" name=\"mines\"	 min=4 max=5000 value=%s /></td><td><input style=\"width:120px;\" type=\"button\" value=\"hard\"	onclick=\"hard();	\" /></td></tr>", miness.begin());
		if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");	//
		if_fail_fef(::llc::append_string(output, "<tr><td colspan=2><input style=\"width:100%;\" type=\"submit\" value=\"Start new game!\"/></td></tr>"), "%s", "Out of memory?");	//
		if_fail_fef(::llc::append_string(output, " </table>")	, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "</form>")		, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, "</td>")	, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, "</tr>")	, "%s", "Out of memory?");

		}
	}
	if_fail_fef(::llc::append_string(output, "\n</table>")	, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "\n</body>")	, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "\n</html>")	, "%s", "Out of memory?");
	if(output.size()) {
		OutputDebugStringA(output.begin());
		OutputDebugStringA("\n");
	}
	return 0;
}
