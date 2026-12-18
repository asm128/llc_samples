#include "llc_string_compose.h"
#include "btl_mineback.h"

#include "llc_cgi_app_impl_v2.h"

#include "llc_file.h"
#include "llc_json_expression.h"
#include "llc_stdstring.h"
#include "llc_chrono.h"
#include "llc_parse.h"
#include "llc_base64.h"
#include "llc_keyval_view.h"

LLC_USING_TYPEINT();

LLC_OS_ENTRY_POINT(::llc::cgiMain);

::llc::err_t									gameStateId						(::llc::array_pod<sc_t> & fileName, const ::llc::vcst_t & ip, const ::llc::vcst_t & port)	{
	::llc::array_pod<sc_t>							temp;
	if_fail_fef(temp.append(ip)		, "%s", "Out of memory?");
	if_fail_fef(temp.push_back('_')	, "%s", "Out of memory?");
	if_fail_fef(temp.append(port)	, "%s", "Out of memory?");
	char												nowstr[128]						= {};
	uint64_t											now								= ::llc::timeCurrentInUs();
	sprintf_s(nowstr, "_%.llu", now);
	if_fail_fef(temp.append(::llc::vcst_t{nowstr}), "%s", "Out of memory?");
	if_fail_fef(::llc::base64EncodeFS(temp.as<::llc::u0_c>(), fileName)		, "%s", "Out of memory?");
	return 0;
}

::llc::err_t									gameStateSave					(::btl::SMineBack & gameState, const ::llc::view_const_string & idGame)	{
	::llc::array_pod<u0_t>							gameStateBytes					= {};
	gameState.Save(gameStateBytes);
	::llc::array_pod<sc_t>							fileName						= idGame;
	fileName.append(".bms");
	if_fail_fef(::llc::fileFromMemory({fileName.begin(), fileName.size()}, gameStateBytes), "Failed to write to file '%s'.", fileName.begin());
	return 0;
}

// Returns 0 if the game is active
// Returns 1 if the game is lost
// Returns 2 if the game is won
::llc::err_t									gameStateLoad					(::btl::SMineBack & gameState, const ::llc::view_const_string & idGame)	{
	::llc::array_pod<sc_t>							fileName						= idGame;
	fileName.append(".bms");
	::llc::array_pod<u0_t>							rleEncoded						= {};
	if_fail_fef(::llc::fileToMemory({fileName.begin(), fileName.size()}, rleEncoded), "Failed to load game state file '%s'.", fileName.begin());
	return gameState.Load(rleEncoded);
}

static	const ::llc::view_const_string			STR_RESPONSE_METHOD_INVALID		= "{ \"status\" : 403, \"description\" :\"Forbidden - Available method/command combinations are: \n- GET / Start, \n- POST / Continue, \n- POST / Step, \n- POST / Flag, \n- POST / Wipe, \n- POST / Hold.\" }\r\n";

::llc::err_t									output_board_generate			(const ::llc::n2<uint32_t> & boardMetrics, const ::llc::view_bit<uint64_t> & cells, ::llc::array_pod<sc_t> & output)	{
	if_fail_fef(output.push_back('[')									, "%s", "Out of memory?");
	for(uint32_t row = 0; row < boardMetrics.y; ++row) {
		if_fail_fef(::llc::append_string(output, "\n["), "%s", "Out of memory?");
		for(uint32_t x = 0; x < boardMetrics.x; ++x) {
			const bool									cell							= cells[row * boardMetrics.x + x];
			if_fail_fef(output.push_back(cell ? '1' : '0'), "%s", "Out of memory?");
			if(x < (boardMetrics.x - 1))
				if_fail_fef(output.push_back(','), "%s", "Out of memory?");
		}
		if_fail_fef(output.push_back(']'), "%s", "Out of memory?");
		if(row < (boardMetrics.y - 1))
			if_fail_fef(output.push_back(','), "%s", "Out of memory?");
	}
	if_fail_fef(::llc::append_string(output, "\n]"), "%s", "Out of memory?");
	return 0;
}

::llc::err_t									output_error_invalid_cell		(const ::llc::n2<uint32_t> & actionCellCoord, ::llc::array_pod<sc_t> & output)	{
	char												temp			[256]			= {};
	static constexpr	const char						responseFormat	[]				= "{ \"status\" : 400, \"description\" :\"Bad Request - Invalid cell: '{\"x\": %u, \"u\": %u}'.\" }\r\n";
	sprintf_s(temp, responseFormat, actionCellCoord.x, actionCellCoord.y);
	if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", temp);
	return 0;
}

struct SMineBackOutputSymbols {
	::llc::view_const_string						Boom							= "\"B\"";
	::llc::view_const_string						What							= "\"?\"";
	::llc::view_const_string						Flag							= "\"!\"";
	::llc::view_const_string						Hide							= "\"~\"";
	::llc::view_const_string						Fail							= "\"f\"";
	::llc::view_const_string						Mine							= "\"*\"";
};

::llc::err_t									output_cell						(const SMineBackOutputSymbols & symbols, const ::btl::SMineBackCell & cellData, const uint8_t cellHint, ::llc::array_pod<sc_t> & output)	{
	if(cellData.Boom) {
		if_fail_fef(output.append(symbols.Boom), "%s", "Out of memory?");
	}
	else if(false == cellData.Show) {
		if(cellData.Flag) {
			if_fail_fef(output.append(symbols.Flag), "%s", "Out of memory?");
		}
		else if(cellData.What) {
			if_fail_fef(output.append(symbols.What), "%s", "Out of memory?");
		}
		else {
			if_fail_fef(output.append(symbols.Hide), "%s", "Out of memory?");
		}
	}
	else {
		if_fail_fef(output.push_back('"')			, "%s", "Out of memory?");
		if(cellHint > 0) {
			if_fail_fef(output.push_back('0' + cellHint)	, "%s", "Out of memory?");
		}
		else {
			if_fail_fef(output.push_back(' ')	, "%s", "Out of memory?");
		}
		if_fail_fef(output.push_back('"')			, "%s", "Out of memory?");
	}
	return 0;
}

::llc::err_t									output_cell_ad					(const SMineBackOutputSymbols & symbols, const ::btl::SMineBackCell & cellData, const uint8_t cellHint, ::llc::array_pod<sc_t> & output)	{
	if(cellData.Boom) {
		if_fail_fef(output.append(symbols.Boom), "%s", "Out of memory?");
	}
	else if(false == cellData.Show) {
		if(cellData.Flag && false == cellData.Mine) {
			if_fail_fef(output.append(symbols.Fail), "%s", "Out of memory?");
		}
		else if(cellData.Flag) {
			if_fail_fef(output.append(symbols.Flag), "%s", "Out of memory?");
		}
		else if(cellData.Mine) {
			if_fail_fef(output.append(symbols.Mine), "%s", "Out of memory?");
		}
		else if(cellData.What) {
			if_fail_fef(output.append(symbols.What), "%s", "Out of memory?");
		}
		else {
			if_fail_fef(output.append(symbols.Hide), "%s", "Out of memory?");
		}
	}
	else {
		if_fail_fef(output.push_back('"')			, "%s", "Out of memory?");
		if(cellHint > 0) {
			if_fail_fef(output.push_back('0' + cellHint)	, "%s", "Out of memory?");
		}
		else {
			if_fail_fef(output.push_back(' ')	, "%s", "Out of memory?");
		}
		if_fail_fef(output.push_back('"')			, "%s", "Out of memory?");
	}
	return 0;
}

::llc::err_t									output_game						(::btl::SMineBack & gameState, bool won, bool blast, const ::llc::n2<int32_t> & blastCoord, const ::llc::vcst_t & idGame, ::llc::array_pod<sc_t> & output)	{
	char												temp[1024]						= {};
	const ::llc::n2<uint32_t>						boardMetrics					= gameState.GameState.BlockBased ? gameState.GameState.BoardSize : gameState.Board.metrics();

	::llc::imgmono<uint64_t>					cellsMines; if_fail_fef(cellsMines.resize(boardMetrics)	, "%s", "Out of memory?");
	::llc::imgmono<uint64_t>					cellsShows; if_fail_fef(cellsShows.resize(boardMetrics)	, "%s", "Out of memory?");
	const uint32_t										totalMines						= gameState.GetMines(cellsMines.View);
	const uint32_t										totalShows						= gameState.GetShows(cellsShows.View);
	if(false == won)
		won												= ((boardMetrics.x * boardMetrics.y - totalShows) <= totalMines && false == blast);

//#define ROWS_AS_KEYS
	if_fail_fef(output.push_back('{'), "%s", "Out of memory?");	// Open main object

	if_fail_fef(::llc::append_string(output, "\"game_id\":")										, "%s", "Out of memory?");
	if_fail_fef(output.push_back('"')																		, "%s", "Out of memory?");
	if_fail_fef(output.append(idGame)																		, "%s", "Out of memory?");
	if_fail_fef(output.push_back('"')																		, "%s", "Out of memory?");

	sprintf_s(temp, "%u", gameState.GameState.MineCount);
	if_fail_fef(::llc::append_string(output, ",\"mine_count\":"), "%s", "Out of memory?");
	if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");
	sprintf_s(temp, "%llu", gameState.GameState.Time.Offset);
	if_fail_fef(::llc::append_string(output, ",\"time_start\":"), "%s", "Out of memory?");
	if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");
	if(0 < gameState.GameState.Time.Count) {
		sprintf_s(temp, "%llu", gameState.GameState.Time.Count);
		if_fail_fef(::llc::append_string(output, ",\"time_elapsed\":"), "%s", "Out of memory?");
		if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");
		sprintf_s(temp, "%llu", gameState.GameState.Time.Offset + gameState.GameState.Time.Count);
		if_fail_fef(::llc::append_string(output, ",\"time_end\":"), "%s", "Out of memory?");
		//if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");
		//sprintf_s(temp, "%llu", gameState.GameState.Time.Count);
		//if_fail_fef(output.append_string(",\"play_seconds\":"), "%s", "Out of memory?");
	}
	else {
		sprintf_s(temp, "%llu", ::llc::timeCurrent() - gameState.GameState.Time.Offset);
		if_fail_fef(::llc::append_string(output, ",\"time_elapsed\":"), "%s", "Out of memory?");
	}
	if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");

	if_fail_fef(::llc::append_string(output, ",\"dead\":")										, "%s", "Out of memory?");
	if_fail_fef(output.append(blast ? ::llc::view_const_string{"true"} : ::llc::view_const_string{"false"})	, "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, ",\"won\":")											, "%s", "Out of memory?");
	if_fail_fef(output.append(won ? ::llc::view_const_string{"true"}: ::llc::view_const_string{"false"})		, "%s", "Out of memory?");
	if(blast) {
		sprintf_s(temp, ", \"blast\":{\"x\":%u,\"y\":%u}", blastCoord.x, blastCoord.y);
		if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");
	}
	::llc::img<uint8_t>								hints;
	if_fail_fef(hints.resize(boardMetrics, 0), "%s", "");
	gameState.GetHints(hints.View);
//#define MINESWEEPER_DEBUG
#if defined(MINESWEEPER_DEBUG)
	::llc::imgmono<uint64_t>					cellsFlags; if_fail_fef(cellsFlags.resize(boardMetrics)	, "%s", "Out of memory?");
	::llc::imgmono<uint64_t>					cellsHolds; if_fail_fef(cellsHolds.resize(boardMetrics)	, "%s", "Out of memory?");
	const uint32_t										totalFlags						= gameState.GetFlags(cellsFlags.View);
	const uint32_t										totalHolds						= gameState.GetHolds(cellsHolds.View);
	if_fail_fef(::llc::append_string(output, "\n,\"mines\":")	, "%s", "Out of memory?"); if_fail_fef(::output_board_generate(boardMetrics, cellsMines.View, output), "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "\n,\"flags\":")	, "%s", "Out of memory?"); if_fail_fef(::output_board_generate(boardMetrics, cellsFlags.View, output), "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "\n,\"holds\":")	, "%s", "Out of memory?"); if_fail_fef(::output_board_generate(boardMetrics, cellsHolds.View, output), "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "\n,\"shows\":")	, "%s", "Out of memory?"); if_fail_fef(::output_board_generate(boardMetrics, cellsShows.View, output), "%s", "Out of memory?");
	if_fail_fef(::llc::append_string(output, "\n,\"hints\":")	, "%s", "Out of memory?");
	if_fail_fef(output.push_back('[')									, "%s", "Out of memory?");
	for(uint32_t row = 0; row < boardMetrics.y; ++row) {
		if_fail_fef(::llc::append_string(output, "\n["), "%s", "Out of memory?");
		for(uint32_t x = 0; x < boardMetrics.x; ++x) {
			const uint8_t										cell							= hints[row][x];
			if_fail_fef(output.push_back('0' + cell), "%s", "Out of memory?");
			if(x < (boardMetrics.x - 1))
				if_fail_fef(output.push_back(','), "%s", "Out of memory?");
		}
		if_fail_fef(output.push_back(']'), "%s", "Out of memory?");
		if(row < (boardMetrics.y - 1))
			if_fail_fef(output.push_back(','), "%s", "Out of memory?");
	}
	if_fail_fef(::llc::append_string(output, "\n]"), "%s", "Out of memory?");
#endif
	if_fail_fef(::llc::append_string(output, "\n,\"board\":")	, "%s", "Out of memory?");
	if_fail_fef(output.push_back('[')									, "%s", "Out of memory?");
	::SMineBackOutputSymbols								symbols;
	for(uint32_t y = 0; y < boardMetrics.y; ++y) {
		if_fail_fef(::llc::append_string(output, "\n["), "%s", "Out of memory?");
		for(uint32_t x = 0; x < boardMetrics.x; ++x) {
			const ::btl::SMineBackCell							* cellData							= 0;
			gameState.GetCell({x, y}, &cellData);
			const uint8_t										cellHint							= hints[y][x];
			if(false == blast)
				::output_cell(symbols, cellData ? *cellData : ::btl::SMineBackCell{}, cellHint, output);
			else
				::output_cell_ad(symbols, cellData ? *cellData : ::btl::SMineBackCell{}, cellHint, output);
			if(x < (boardMetrics.x - 1))
				if_fail_fef(output.push_back(','), "%s", "Out of memory?");
		}
		if_fail_fef(output.push_back(']'), "%s", "Out of memory?");
		if(y < (boardMetrics.y - 1))
			if_fail_fef(output.push_back(','), "%s", "Out of memory?");
	}
	if_fail_fef(::llc::append_string(output, "\n]"), "%s", "Out of memory?");

	if_fail_fef(output.push_back('}'), "%s", "Out of memory?");	// Close main object
	return 0;
}

struct SActionResult {
	::llc::array_pod<sc_t>						StrIdGame						;
	::llc::view_const_string						IdGame							;
	bool											Blast							= false;
	bool											Won								= false;
	::llc::n2<int32_t>							BlastCoord						= {-1, -1};
};

::llc::err_t									update_game						(::btl::SMineBack & gameState, ::llc::SHTTPAPIRequest & requestReceived, ::SActionResult & actionResult, ::llc::array_pod<sc_t> & output)		{
	::llc::array_pod<sc_t>							requestPath						= requestReceived.Path;
	::llc::tolower(requestPath);
	char												temp[1024]						= {};
	::llc::view_const_string							actionCellX;
	::llc::view_const_string							actionCellY;
	::llc::n2<uint32_t>							actionCellCoord						= {(uint32_t)-1, (uint32_t)-1};
	::llc::view_const_string							action;
	const ::llc::view<const ::llc::kv<::llc::vcst_t>>	queryStringKeyVals = requestReceived.QueryStringKeyVals;
	if(requestReceived.Method == ::llc::HTTP_METHOD_GET) {
		if(::llc::vcst_t{"start"}		== ::llc::vcst_t{requestPath.begin(), requestPath.size()}) {
			::llc::view_const_string						boardWidth						= {};
			::llc::view_const_string						boardHeigth						= {};
			::llc::view_const_string						mineCount						= {};
			::llc::find(::llc::vcst_t{"width"	}, queryStringKeyVals, boardWidth	);
			::llc::find(::llc::vcst_t{"height"	}, queryStringKeyVals, boardHeigth	);
			::llc::find(::llc::vcst_t{"mines"	}, queryStringKeyVals, mineCount	);
			::llc::n2<uint32_t>						boardMetrics					= {};
			::llc::parseIntegerDecimal(boardWidth , boardMetrics.x);
			::llc::parseIntegerDecimal(boardHeigth, boardMetrics.y);
			if( false == ::llc::in_range(boardMetrics.x, 2U, 256U)
			 || false == ::llc::in_range(boardMetrics.y, 2U, 256U)
			 ) {
				static constexpr	const char					responseFormat	[]				= "{ \"status\" : 400, \"description\" :\"Bad Request - Invalid board size: {%u, %u}.\" }\r\n";
				sprintf_s(temp, responseFormat, boardMetrics.x, boardMetrics.y);
				if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");
				return -1;
			}
			const uint32_t									totalCells						= boardMetrics.x * boardMetrics.y;
			uint32_t										countMines						= 0;
			::llc::parseIntegerDecimal(mineCount, countMines);

			if(0 == countMines || countMines > (totalCells / 2)) countMines
				= (totalCells > 500) ? (uint32_t)::llc::max(1.0, boardMetrics.Length()) * 4
				: (totalCells > 200) ? (uint32_t)::llc::max(1.0, boardMetrics.Length()) * 3
				: (totalCells > 100) ? (uint32_t)::llc::max(1.0, boardMetrics.Length()) * 2
				: (uint32_t)::llc::max(1.0, boardMetrics.Length())
				;

			gameState.Start(boardMetrics, countMines);
			if_fail_fef(::gameStateId(actionResult.StrIdGame, requestReceived.Ip, requestReceived.Port), "%s", "Unknown error");
			actionResult.IdGame							= {actionResult.StrIdGame.begin(), actionResult.StrIdGame.size()};
			if_fail_fef(::gameStateSave(gameState, actionResult.IdGame), "Cannot save file state. %s", "Unknown error");
			return 0;
		}
		else if(::llc::vcst_t{"action"} == ::llc::vcst_t{requestPath.begin(), requestPath.size()}) {
			if(::llc::failed(::llc::find(::llc::vcst_t{"game_id"}, queryStringKeyVals, actionResult.IdGame))) {
				static constexpr	const char					responseFormat	[]				= "{ \"status\" : 400, \"description\" :\"Bad Request - 'game_id' element not found in querystring.\" }\r\n";
				if_fail_fef(output.append(::llc::view_const_string{responseFormat}), "%s", "Out of memory?");
				return -1;
			}
			::llc::err_t									idxCommandNode						= ::llc::find(::llc::vcst_t{"name"	}, queryStringKeyVals, action)		; (void)idxCommandNode;
			::llc::err_t									idxActionCellX						= ::llc::find(::llc::vcst_t{"x"	}, queryStringKeyVals, actionCellX)	; (void)idxActionCellX;
			::llc::err_t									idxActionCellY						= ::llc::find(::llc::vcst_t{"y"	}, queryStringKeyVals, actionCellY)	; (void)idxActionCellY;
		}
		else {
			if_fail_fef(::llc::append_string(output, "{ \"status\" : 400, \"description\" :\"Bad Request - Invalid command: '")	, "%s", "Out of memory?");
			if_fail_fef(output.append(requestPath)																							, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, "'.\" }\r\n")																, "%s", "Out of memory?");
			return -1;
		}
	}
	else {	// Pick up action from POST body
		::llc::SJSONReader								requestCommands					= {};
		if(::llc::failed(::llc::readerRead(requestCommands.Reader, {requestReceived.ContentBody.begin(), requestReceived.ContentBody.size()}, ::llc::jsonReaderRulesSet(requestCommands.Reader), (::llc::u1_t)::llc::JSON_PARSE_LLC))) {
			static constexpr	const char					responseFormat	[]				= "{ \"status\" : 400, \"description\" :\"Bad Request - Content body received is not a valid application/json document. Error at position %u.\" }\r\n";
			sprintf_s(temp, responseFormat, requestCommands.Reader.State.IndexCurrentChar);
			if_fail_fef(output.append(::llc::view_const_string{temp}), "%s", "Out of memory?");
			return -1;
		}
		if(::llc::failed(::llc::jsonExpressionResolve(::llc::vcst_t{"game_id"}, requestCommands, 0, actionResult.IdGame))) {
			static constexpr	const char					responseFormat	[]				= "{ \"status\" : 400, \"description\" :\"Bad Request - 'game_id' element not found in json document.\" }\r\n";
			if_fail_fef(output.append(::llc::view_const_string{responseFormat}), "%s", "Out of memory?");
			return -1;
		}
		::llc::err_t									idxCommandNode						= ::llc::jsonExpressionResolve(::llc::vcst_t{"action.name" }, requestCommands, 0, action)		; (void)idxCommandNode;
		::llc::err_t									idxActionCellX						= ::llc::jsonExpressionResolve(::llc::vcst_t{"action.x"	}, requestCommands, 0, actionCellX)	; (void)idxActionCellX;
		::llc::err_t									idxActionCellY						= ::llc::jsonExpressionResolve(::llc::vcst_t{"action.y"	}, requestCommands, 0, actionCellY)	; (void)idxActionCellY;
	}
	::llc::parseIntegerDecimal(actionCellX, actionCellCoord.x);
	::llc::parseIntegerDecimal(actionCellY, actionCellCoord.y);
	::llc::err_t									isGameFinished						= ::gameStateLoad(gameState, actionResult.IdGame);
	if(::llc::failed(isGameFinished)) {
		if_fail_fef(::llc::append_string(output, "{ \"status\" : 400, \"description\" :\"Bad Request - Cannot load state for game_id: '"), "%s", "Out of memory?");
		if_fail_fef(output.append(actionResult.IdGame)																			, "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "'.\" }\r\n")																			, "%s", "Out of memory?");
		return -1;
	}
	bool											validCell							= ::llc::in_range(actionCellCoord, {}, gameState.GameState.BlockBased ? gameState.GameState.BoardSize : gameState.Board.metrics());
	if(1 == isGameFinished)
		actionResult.Blast							= true;
	else if(2 == isGameFinished)
		actionResult.Won							= true;
	else {
			 if(::llc::view_const_string{"continue"	}	== action) {}
		else if(::llc::view_const_string{"flag"}		== action) { if(false == validCell) { output_error_invalid_cell(actionCellCoord, output); return -1; } gameState.Flag(actionCellCoord); if_fail_fef(::gameStateSave(gameState, actionResult.IdGame), "%s", "Failed to save game state."); }
		else if(::llc::view_const_string{"hold"}		== action) { if(false == validCell) { output_error_invalid_cell(actionCellCoord, output); return -1; } gameState.Hold(actionCellCoord); if_fail_fef(::gameStateSave(gameState, actionResult.IdGame), "%s", "Failed to save game state."); }
		else if(::llc::view_const_string{"step"}		== action) { if(false == validCell) { output_error_invalid_cell(actionCellCoord, output); return -1; }
			int32_t										dead								= gameState.Step(actionCellCoord);
			if(dead > 0)
				actionResult.Blast										= true;
			if_fail_fef(::gameStateSave(gameState, actionResult.IdGame), "%s", "Failed to save game state.");
		}
		else {
			if_fail_fef(::llc::append_string(output, "{ \"status\" : 400, \"description\" :\"Bad Request - Invalid command: '")	, "%s", "Out of memory?");
			if_fail_fef(output.append(action)																			, "%s", "Out of memory?");
			if_fail_fef(::llc::append_string(output, "'.\" }\r\n")																, "%s", "Out of memory?");
			return -1;
		}
	}
	if(actionResult.Blast) {
		gameState.GetBlast(actionCellCoord);
		actionResult.BlastCoord						= actionCellCoord.template Cast<int32_t>();
	}
	return 0;
}

::llc::err_t									llc_cgi_generate_output			(::llc::SCGIRuntimeValues & runtimeValues, ::llc::string & output)	{
	::srand((uint32_t)::llc::timeCurrentInUs());

	::llc::SHTTPAPIRequest								requestReceived					= {};
	bool												isCGIEnviron					= ::llc::httpRequestInit(requestReceived, runtimeValues, true);
	::llc::aobj<::llc::kv<::llc::vcst_t>>			environViews;
	if (isCGIEnviron) {
		if_fail_fef(::llc::append_string(output, "Content-type: application/json\r\nCache-Control: no-cache\r\n"), "%s", "Out of memory?");
		if_fail_fef(::llc::append_string(output, "\r\n")								, "%s", "Out of memory?");
		const ::llc::vcst_t						allowedMethods	[]				=
			{ ::llc::vcst_t{"GET"}
			, ::llc::vcst_t{"POST"}
			};
		environViews = runtimeValues.RuntimeValues.EntryPointArgs.Environment;
		if(-1 == ::llc::keyValVerify(environViews, "REQUEST_METHOD", allowedMethods)) {
			if_fail_fef(output.append(STR_RESPONSE_METHOD_INVALID), "%s", "Out of memory?");
			return 1;
		}
	}

	::btl::SMineBack									gameState						= {};
	SActionResult										actionResult					= {};
	if_fail_fef(::update_game(gameState, requestReceived, actionResult, output), "%s", "ERror");
	::output_game(gameState, actionResult.Won, actionResult.Blast, actionResult.BlastCoord, {actionResult.StrIdGame.begin(), actionResult.StrIdGame.size()}, output);
	if(output.size()) {
		OutputDebugStringA(output.begin());
		OutputDebugStringA("\n");
	}
	return 0;
}
