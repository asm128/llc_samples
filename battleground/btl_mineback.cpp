#include "btl_mineback.h"
#include "llc_chrono.h"
#include "llc_encoding.h"
#include "llc_deflate.h"

LLC_USING_TYPEINT();

static	::llc::n2<uint32_t>	getBlockCount				(const ::llc::n2<uint32_t> boardMetrics, const ::llc::n2<uint32_t> blockMetrics)	{
	return
		{ boardMetrics.x / blockMetrics.x + one_if(boardMetrics.x % blockMetrics.x)
		, boardMetrics.y / blockMetrics.y + one_if(boardMetrics.y % blockMetrics.y)
		};
}

static	::llc::n2<uint32_t>	getBlockFromCoord			(const ::llc::n2<uint32_t> boardMetrics, const ::llc::n2<uint32_t> blockMetrics)	{
	return
		{ boardMetrics.x / blockMetrics.x
		, boardMetrics.y / blockMetrics.y
		};
}

static	::llc::n2<uint32_t>	getLocalCoordFromCoord		(const ::llc::n2<uint32_t> boardMetrics, const ::llc::n2<uint32_t> blockMetrics)	{
	return
		{ boardMetrics.x % blockMetrics.x
		, boardMetrics.y % blockMetrics.y
		};
}

::llc::err_t						btl::SMineBack::GetBlast	(::llc::n2<uint32_t> & out_coord)	const {
	if(GameState.BlockBased)
		out_coord							= GameState.BlastCoord;
	else {
		const ::llc::n2<uint32_t>	gridMetrix = Board.metrics();
		for(uint32_t y = 0; y < gridMetrix.y; ++y) {
			for(uint32_t x = 0; x < gridMetrix.x; ++x) {
				const uint8_t							value						=	Board[y][x].Boom ? 1 : 0;
				if(value > 0) {
					out_coord							= {x, y};
					return 1;
				}
			}
		}
	}
	return 0;
}

#define ASSIGN_GRID_BOOL(value_, total_) {										\
	for(uint32_t y = 0; y < gridMetrix.y; ++y) {								\
		const uint32_t offset = y * gridMetrix.x;								\
		for(uint32_t x = 0; x < gridMetrix.x; ++x) {							\
			const ::btl::SMineBackCell * cellValue = 0;							\
			GetCell({x ,y}, &cellValue);										\
			uint8_t	value =	(0 == cellValue) ? 0 : cellValue->value_ ? 1 : 0;	\
			out_Cells[offset + x] = value;										\
			if(value)															\
				total_ += value;												\
		}																		\
	}																			\
}

::llc::err_t						btl::SMineBack::GetMines	(::llc::view_bit<uint64_t> & out_Cells)	const	{ uint32_t total = 0;	const ::llc::n2<uint32_t> gridMetrix = (GameState.BlockBased) ? GameState.BoardSize : Board.metrics(); ASSIGN_GRID_BOOL(Mine, total); return total; }
::llc::err_t						btl::SMineBack::GetFlags	(::llc::view_bit<uint64_t> & out_Cells)	const	{ uint32_t total = 0;	const ::llc::n2<uint32_t> gridMetrix = (GameState.BlockBased) ? GameState.BoardSize : Board.metrics(); ASSIGN_GRID_BOOL(Flag, total); return total; }
::llc::err_t						btl::SMineBack::GetHolds	(::llc::view_bit<uint64_t> & out_Cells)	const	{ uint32_t total = 0;	const ::llc::n2<uint32_t> gridMetrix = (GameState.BlockBased) ? GameState.BoardSize : Board.metrics(); ASSIGN_GRID_BOOL(What, total); return total; }
::llc::err_t						btl::SMineBack::GetShows	(::llc::view_bit<uint64_t> & out_Cells)	const	{ uint32_t total = 0;	const ::llc::n2<uint32_t> gridMetrix = (GameState.BlockBased) ? GameState.BoardSize : Board.metrics(); ASSIGN_GRID_BOOL(Show, total); return total; }
::llc::err_t						btl::SMineBack::GetHints	(::llc::grid<uint8_t> & out_Cells)	const	{						const ::llc::n2<uint32_t> gridMetrix = (GameState.BlockBased) ? GameState.BoardSize : Board.metrics();
	for(int32_t y = 0; y < (int32_t)gridMetrix.y; ++y)
	for(int32_t x = 0; x < (int32_t)gridMetrix.x; ++x) {
		const ::btl::SMineBackCell				* cellValue					= 0;
		GetCell({(uint32_t)x, (uint32_t)y}, &cellValue);
		//if(false == cellValue->Show)
		//	continue;
		if(cellValue && cellValue->Mine)
			continue;
		uint8_t									& out				= out_Cells[y][x]		= 0;
		::llc::n2<int32_t>					coordToTest			= {};	// actually by making this uint32_t we could easily change all the conditions to be coordToTest.i < gridMetrix.i. However, I'm too lazy to start optimizing what's hardly the bottleneck
		const ::btl::SMineBackCell				* cellValueToTest	= 0;
		coordToTest	= {x - 1, y - 1	};	if(coordToTest.y >= 0 && coordToTest.x >= 0)										{ if(-1 != GetCell(coordToTest.Cast<uint32_t>(), &cellValueToTest) && 0 != cellValueToTest && cellValueToTest->Mine) ++out; }
		coordToTest	= {x	, y - 1	};	if(coordToTest.y >= 0)																{ if(-1 != GetCell(coordToTest.Cast<uint32_t>(), &cellValueToTest) && 0 != cellValueToTest && cellValueToTest->Mine) ++out; }
		coordToTest	= {x + 1, y - 1	};	if(coordToTest.y >= 0 && coordToTest.x < (int32_t)gridMetrix.x)						{ if(-1 != GetCell(coordToTest.Cast<uint32_t>(), &cellValueToTest) && 0 != cellValueToTest && cellValueToTest->Mine) ++out; }
		coordToTest	= {x - 1, y		};	if(coordToTest.x >= 0)																{ if(-1 != GetCell(coordToTest.Cast<uint32_t>(), &cellValueToTest) && 0 != cellValueToTest && cellValueToTest->Mine) ++out; }
		coordToTest	= {x + 1, y		};	if(coordToTest.x < (int32_t)gridMetrix.x)											{ if(-1 != GetCell(coordToTest.Cast<uint32_t>(), &cellValueToTest) && 0 != cellValueToTest && cellValueToTest->Mine) ++out; }
		coordToTest	= {x - 1, y + 1	};	if(coordToTest.y < (int32_t)gridMetrix.y && coordToTest.x >= 0)						{ if(-1 != GetCell(coordToTest.Cast<uint32_t>(), &cellValueToTest) && 0 != cellValueToTest && cellValueToTest->Mine) ++out; }
		coordToTest	= {x	, y + 1	};	if(coordToTest.y < (int32_t)gridMetrix.y)											{ if(-1 != GetCell(coordToTest.Cast<uint32_t>(), &cellValueToTest) && 0 != cellValueToTest && cellValueToTest->Mine) ++out; }
		coordToTest	= {x + 1, y + 1	};	if(coordToTest.y < (int32_t)gridMetrix.y && coordToTest.x < (int32_t)gridMetrix.x)	{ if(-1 != GetCell(coordToTest.Cast<uint32_t>(), &cellValueToTest) && 0 != cellValueToTest && cellValueToTest->Mine) ++out; }
	}
	return 0;
}

static	::llc::err_t				uncoverCell						(::llc::grid<::btl::SMineBackCell> & board, const ::llc::grid<uint8_t> & hints, const ::llc::n2<uint32_t> & cellOffset, const ::llc::n2<uint32_t> & boardSize, const ::llc::n2<int32_t> localCellCoord, ::llc::array_pod<::llc::n2<uint32_t>> & outOfRangeCells);
static	::llc::err_t				uncoverCellIfNeeded				(::llc::grid<::btl::SMineBackCell> & board, const ::llc::grid<uint8_t> & hints, const ::llc::n2<uint32_t> & cellOffset, const ::llc::n2<uint32_t> & boardSize, const ::llc::n2<int32_t> localCellCoord, ::llc::array_pod<::llc::n2<uint32_t>> & outOfRangeCells) {
	const ::btl::SMineBackCell				cellToTest						= board[localCellCoord.y][localCellCoord.x];
	if(false == cellToTest.Mine && false == cellToTest.Show)
		::uncoverCell(board, hints, cellOffset, boardSize, localCellCoord, outOfRangeCells);
	return 0;
}

static	::llc::err_t				enqueueCellIfNeeded				(const ::llc::n2<uint32_t> & cellOffset, const ::llc::n2<uint32_t> & boardSize, const ::llc::n2<int32_t> localCellCoord, ::llc::array_pod<::llc::n2<uint32_t>> & outOfRangeCells) {
	const ::llc::n2<uint32_t>			globalCoordToTest				= cellOffset + localCellCoord.Cast<uint32_t>();
	if(::llc::in_range(globalCoordToTest, {}, boardSize) && 0 > ::llc::find(globalCoordToTest, {outOfRangeCells.begin(), outOfRangeCells.size()}))
		if_fail_fef(outOfRangeCells.push_back(globalCoordToTest), "%s", "Out of memory?");
	return 0;
}

static	::llc::err_t				uncoverCell						(::llc::grid<::btl::SMineBackCell> & block, const ::llc::grid<uint8_t> & hints, const ::llc::n2<uint32_t> & cellOffset, const ::llc::n2<uint32_t> & boardSize, const ::llc::n2<int32_t> localCellCoord, ::llc::array_pod<::llc::n2<uint32_t>> & outOfRangeCells) {
	::btl::SMineBackCell					& currentCell					= block[localCellCoord.y][localCellCoord.x];
	if(false == currentCell.Mine && false == currentCell.Show) {
		currentCell.Show					= true;
		const ::llc::n2<uint32_t>			gridMetrix						= block.metrics();
		const ::llc::n2<uint32_t>			globalCellCoord					= localCellCoord.Cast<uint32_t>() + cellOffset;
		if(::llc::in_range(globalCellCoord, {}, boardSize) && 0 == hints[cellOffset.y + localCellCoord.y][cellOffset.x + localCellCoord.x]) {
			::llc::n2<int32_t>					coordToTest						= {};	//
			coordToTest	= {localCellCoord.x - 1	, localCellCoord.y - 1	};	if(coordToTest.y >= 0 && coordToTest.x >= 0)										::uncoverCellIfNeeded(block, hints, cellOffset, boardSize, coordToTest, outOfRangeCells); else ::enqueueCellIfNeeded(cellOffset, boardSize, coordToTest, outOfRangeCells);
			coordToTest	= {localCellCoord.x		, localCellCoord.y - 1	};	if(coordToTest.y >= 0)																::uncoverCellIfNeeded(block, hints, cellOffset, boardSize, coordToTest, outOfRangeCells); else ::enqueueCellIfNeeded(cellOffset, boardSize, coordToTest, outOfRangeCells);
			coordToTest	= {localCellCoord.x + 1	, localCellCoord.y - 1	};	if(coordToTest.y >= 0 && coordToTest.x < (int32_t)gridMetrix.x)						::uncoverCellIfNeeded(block, hints, cellOffset, boardSize, coordToTest, outOfRangeCells); else ::enqueueCellIfNeeded(cellOffset, boardSize, coordToTest, outOfRangeCells);
			coordToTest	= {localCellCoord.x - 1	, localCellCoord.y		};	if(coordToTest.x >= 0)																::uncoverCellIfNeeded(block, hints, cellOffset, boardSize, coordToTest, outOfRangeCells); else ::enqueueCellIfNeeded(cellOffset, boardSize, coordToTest, outOfRangeCells);
			coordToTest	= {localCellCoord.x + 1	, localCellCoord.y		};	if(coordToTest.x < (int32_t)gridMetrix.x)											::uncoverCellIfNeeded(block, hints, cellOffset, boardSize, coordToTest, outOfRangeCells); else ::enqueueCellIfNeeded(cellOffset, boardSize, coordToTest, outOfRangeCells);
			coordToTest	= {localCellCoord.x - 1	, localCellCoord.y + 1	};	if(coordToTest.y < (int32_t)gridMetrix.y && coordToTest.x >= 0)						::uncoverCellIfNeeded(block, hints, cellOffset, boardSize, coordToTest, outOfRangeCells); else ::enqueueCellIfNeeded(cellOffset, boardSize, coordToTest, outOfRangeCells);
			coordToTest	= {localCellCoord.x		, localCellCoord.y + 1	};	if(coordToTest.y < (int32_t)gridMetrix.y)											::uncoverCellIfNeeded(block, hints, cellOffset, boardSize, coordToTest, outOfRangeCells); else ::enqueueCellIfNeeded(cellOffset, boardSize, coordToTest, outOfRangeCells);
			coordToTest	= {localCellCoord.x + 1	, localCellCoord.y + 1	};	if(coordToTest.y < (int32_t)gridMetrix.y && coordToTest.x < (int32_t)gridMetrix.x)	::uncoverCellIfNeeded(block, hints, cellOffset, boardSize, coordToTest, outOfRangeCells); else ::enqueueCellIfNeeded(cellOffset, boardSize, coordToTest, outOfRangeCells);
		}
	}
	return 0;
}

::llc::err_t						btl::SMineBack::Flag			(const ::llc::n2<uint32_t> cellCoord)	{ ::btl::SMineBackCell * cellData = 0; GetCell(cellCoord, &cellData); if(false == cellData->Show) { cellData->Flag = !cellData->Flag; cellData->What = false; } return 0; }
::llc::err_t						btl::SMineBack::Hold			(const ::llc::n2<uint32_t> cellCoord)	{ ::btl::SMineBackCell * cellData = 0; GetCell(cellCoord, &cellData); if(false == cellData->Show) { cellData->What = !cellData->What; cellData->Flag = false; } return 0; }
::llc::err_t						btl::SMineBack::Step			(const ::llc::n2<uint32_t> cellCoord)	{ ::btl::SMineBackCell * cellData = 0; GetCell(cellCoord, &cellData);
	if(false == cellData->Show) {
		::llc::n2							boardMetrics				= GameState.BlockBased ? GameState.BoardSize : Board.metrics();
		if(cellData->Mine && false == cellData->Flag)
			cellData->Boom						= true;
		else if(false == cellData->Flag) {
			::llc::img<uint8_t>					hints;
			hints.resize(boardMetrics, {});
			GetHints(hints.View);
			::llc::array_pod<::llc::n2<uint32_t>>	outOfRangeCells;
			if(false == GameState.BlockBased) {
				if_fail_fef(::uncoverCell(Board.View, hints.View, {}, boardMetrics, cellCoord.Cast<int32_t>(), outOfRangeCells), "%s", "Out of memory?");
			}
			else {
				::llc::n2<uint32_t>				cellBlock						= getBlockFromCoord		(cellCoord		, GameState.BlockSize);
				::llc::n2<uint32_t>				cellPosition					= getLocalCoordFromCoord(cellCoord		, GameState.BlockSize);
				::llc::n2<uint32_t>				blockCount						= getBlockCount			(boardMetrics	, GameState.BlockSize);
				uint32_t								blockIndex						= cellBlock.y * blockCount.x + cellBlock.x;
				::llc::n2<int32_t>					localCellCoord					= cellCoord.Cast<int32_t>();
				localCellCoord						-= ::llc::n2<uint32_t>{cellBlock.x * GameState.BlockSize.x, cellBlock.y * GameState.BlockSize.y}.Cast<int32_t>();
				if(0 == BoardBlocks[blockIndex])
					if_fail_fef(BoardBlocks[blockIndex]->resize(GameState.BlockSize, {}), "%s", "Out of memory?");
				if_fail_fef(::uncoverCell(BoardBlocks[blockIndex]->View, hints.View, {cellBlock.x * GameState.BlockSize.x, cellBlock.y * GameState.BlockSize.y}, boardMetrics, localCellCoord, outOfRangeCells), "%s", "Out of memory?");
				for(uint32_t iCell = 0; iCell < outOfRangeCells.size(); ++iCell) {
					const ::llc::n2<uint32_t>			globalCellCoord					= outOfRangeCells[iCell];
					cellBlock							= getBlockFromCoord		(globalCellCoord, GameState.BlockSize);
					cellPosition						= getLocalCoordFromCoord(globalCellCoord, GameState.BlockSize);
					blockCount							= getBlockCount			(boardMetrics	, GameState.BlockSize);
					blockIndex							= cellBlock.y * blockCount.x + cellBlock.x;
					localCellCoord						= globalCellCoord.Cast<int32_t>();
					localCellCoord						-= ::llc::n2<uint32_t>{cellBlock.x * GameState.BlockSize.x, cellBlock.y * GameState.BlockSize.y}.Cast<int32_t>();
					if(0 == BoardBlocks[blockIndex])
						if_fail_fef(BoardBlocks[blockIndex]->resize(GameState.BlockSize, {}), "%s", "Out of memory?");
					if_fail_fef(::uncoverCell(BoardBlocks[blockIndex]->View, hints.View, {cellBlock.x * GameState.BlockSize.x, cellBlock.y * GameState.BlockSize.y}, boardMetrics, localCellCoord, outOfRangeCells), "%s", "Out of memory?");
				}
			}
		}
		if(false == cellData->Boom) {	// Check if we won after uncovering the cell(s)
			::llc::imgmono<uint64_t>		cellsMines;
			::llc::imgmono<uint64_t>		cellsShows;
			if_fail_fef(cellsMines.resize(boardMetrics), "%s", "Out of memory?");
			if_fail_fef(cellsShows.resize(boardMetrics), "%s", "Out of memory?");
			const int32_t							totalShows						= GetShows(cellsShows.View);
			const int32_t							totalMines						= GetMines(cellsMines.View);
			if((boardMetrics.x * boardMetrics.y - totalShows) <= (uint32_t)totalMines && false == cellData->Boom)	// Win!
				GameState.Time.Count				= ::llc::timeCurrent() - GameState.Time.Offset;
		}
		else {
			GameState.BlastCoord				= cellCoord;
			GameState.Blast						= true;
		}
	}
	return cellData->Boom ? 1 : 0;
}

::llc::err_t						btl::SMineBack::Start		(const ::llc::n2<uint32_t> boardMetrics, const uint32_t mineCount)	{
	GameState							= {};
	GameState.BoardSize					= {::llc::max(3U, boardMetrics.x), ::llc::max(3U, boardMetrics.y)};
	GameState.MineCount					= (uint32_t)::llc::max(2.0, ::llc::min((double)mineCount, ((boardMetrics.x * (double)boardMetrics.y) / 4) * 3));
	GameState.Time.Offset				= ::llc::timeCurrent();
	if(false == GameState.BlockBased) { // Old small model (deprecated)
		if_fail_fef(Board.resize(boardMetrics, {}), "Out of memory? Board size: {%u, %u}", boardMetrics.x, boardMetrics.y);
		for(uint32_t iMine = 0; iMine < mineCount; ++iMine) {
			::llc::n2<uint32_t>				cellPosition					= {rand() % boardMetrics.x, rand() % boardMetrics.y};
			::btl::SMineBackCell					* mineData						= &Board[cellPosition.y][cellPosition.x];
			while(mineData->Mine) {
				cellPosition						= {rand() % boardMetrics.x, rand() % boardMetrics.y};
				mineData							= &Board[cellPosition.y][cellPosition.x];
			}
			mineData->Mine						= true;
		}
	}
	else { // Block-based model
		const ::llc::n2<uint32_t>			blockCount					= ::getBlockCount(boardMetrics, GameState.BlockSize);
		if_fail_fef(BoardBlocks.resize(blockCount.x * blockCount.y), "Out of memory? Board size: {%u, %u}", boardMetrics.x, boardMetrics.y);
		for(uint32_t iMine = 0; iMine < mineCount; ++iMine) {
			::llc::n2<uint32_t>				cellPosition					= {rand() % boardMetrics.x, rand() % boardMetrics.y};
			::btl::SMineBackCell					* cellData						= 0;
			GetCell(cellPosition, &cellData);
			while(cellData->Mine) {
				cellPosition						= {rand() % boardMetrics.x, rand() % boardMetrics.y};
				GetCell(cellPosition, &cellData);
			}
			cellData->Mine						= true;
		}
	}
	return 0;
}

::llc::err_t						btl::SMineBack::Save			(::llc::array_pod<u0_t> & bytes)	{
	if(false == GameState.BlockBased) {
		::llc::array_pod<u0_t>				rleDecoded						= {};
		const ::llc::n2<uint32_t>			boardMetrics						= Board.metrics();
		if_fail_fef(rleDecoded.append((const u0_t*)&boardMetrics, sizeof(boardMetrics)) , "%s", "Out of memory?");
		if_fail_fef(rleDecoded.append((const u0_t*)Board.Texels.begin(), Board.Texels.size()), "%s", "Out of memory?");
		if_fail_fef(::llc::rleEncode(::llc::vcu0_t{rleDecoded.begin(), rleDecoded.size()}, bytes), "%s", "Out of memory?");
		if_fail_fef(bytes.append((const u0_t*)&GameState.Time, sizeof(::llc::range<uint64_t>)), "%s", "Out of memory?");
	}
	else {
		::llc::array_pod<u0_t>				rleDecoded						= {};
		if_fail_fef(rleDecoded.append((const u0_t*)&GameState.BlockSize, sizeof(::llc::n2<uint32_t>)) , "%s", "Out of memory?");
		const uint32_t						blockCount						= (uint32_t)BoardBlocks.size();
		if_fail_fef(rleDecoded.append((const u0_t*)&blockCount, sizeof(blockCount)) , "%s", "Out of memory?");
		for(uint32_t iBlock = 0; iBlock < BoardBlocks.size(); ++iBlock) {
			if(0 == BoardBlocks[iBlock]) {
				if_fail_fef(rleDecoded.push_back(0), "%s", "Out of memory?");
			}
			else {
				if_fail_fef(rleDecoded.push_back(1), "%s", "Out of memory?");
				if_fail_fef(rleDecoded.append((const u0_t*)BoardBlocks[iBlock]->Texels.begin(), BoardBlocks[iBlock]->Texels.size()), "%s", "Out of memory?");
			}
		}
		if_fail_fef(::llc::arrayDeflate({rleDecoded.begin(), rleDecoded.size()}, bytes), "%s", "Out of memory?");
		info_printf("Game state saved. State size: %u. Deflated: %u.", rleDecoded.size(), bytes.size());
		if_fail_fef(bytes.append((const u0_t*)&GameState, sizeof(::btl::SMineBackState)), "%s", "Out of memory?");
	}
	return 0;
}

::llc::err_t						btl::SMineBack::Load			(::llc::vcu0_t	bytes)	{
	if(false == GameState.BlockBased) {
		GameState.Time						= *(::llc::range<uint64_t>*)&bytes[bytes.size() - sizeof(::llc::range<uint64_t>)];
		bytes								= {bytes.begin(), (u2_t)(bytes.size() - sizeof(::llc::range<uint64_t>))};
		::llc::array_pod<u0_t>				gameStateBytes					= {};
		if_fail_fef(::llc::arrayInflate(bytes, gameStateBytes), "%s", "Out of memory or corrupt data!");
		info_printf("Game state loaded. State size: %u. Compressed: %u.", gameStateBytes.size(), bytes.size());
		if_true_fef(gameStateBytes.size() < sizeof(::llc::n2<uint32_t>), "Invalid game state file format: %s.", "Invalid file size");
		const ::llc::n2<uint32_t>			boardMetrics					= *(::llc::n2<uint32_t>*)gameStateBytes.begin();
		if_fail_fef(Board.resize(boardMetrics, {}), "Out of memory? Board size: {%u, %u}", boardMetrics.x, boardMetrics.y);
		memcpy(Board.View.begin(), &gameStateBytes[sizeof(::llc::n2<uint32_t>)], Board.View.size());
		// --- The game is already loaded. Now, we need to get a significant return value from the data we just loaded.
		for(uint32_t y = 0; y < Board.metrics().y; ++y)
		for(uint32_t x = 0; x < Board.metrics().x; ++x)
			if(Board.View[y][x].Boom)
				return 1;
		::llc::imgmono<uint64_t>		cellsMines; if_fail_fef(cellsMines.resize(Board.metrics())	, "%s", "Out of memory?");
		::llc::imgmono<uint64_t>		cellsShows; if_fail_fef(cellsShows.resize(Board.metrics())	, "%s", "Out of memory?");
		const uint32_t							totalMines						= GetMines(cellsMines.View);
		const uint32_t							totalShows						= GetShows(cellsShows.View);
		::llc::img<uint8_t>					hints;
		if_fail_fef(hints.resize(Board.metrics(), 0), "%s", "");
		GetHints(hints.View);
		return ((boardMetrics.x * boardMetrics.y - totalShows) <= totalMines) ? 2 : 0;
	}
	else {
		GameState							= *(::btl::SMineBackState*)&bytes[bytes.size() - sizeof(::btl::SMineBackState)];
		bytes								= {bytes.begin(), (u2_t)(bytes.size() - sizeof(::btl::SMineBackState))};
		::llc::array_pod<u0_t>				gameStateBytes					= {};
		if_fail_fef(::llc::arrayInflate(bytes, gameStateBytes), "%s", "Out of memory or corrupt data!");
		info_printf("Game state loaded. State size: %u. Compressed: %u.", gameStateBytes.size(), bytes.size());
		if_true_fef(gameStateBytes.size() < sizeof(uint32_t), "Invalid game state file format: %s.", "Invalid file size");
		uint32_t								iByteOffset						= 0;
		GameState.BlockSize					= *(const ::llc::n2<uint32_t>*)&gameStateBytes[iByteOffset];
		iByteOffset							+= sizeof(::llc::n2<uint32_t>);
		const uint32_t							blockCount						= *(const uint32_t*)&gameStateBytes[iByteOffset];
		iByteOffset							+= sizeof(uint32_t);
		if_fail_fef(BoardBlocks.resize(blockCount), "%s", "Corrupt file?");
		for(uint32_t iBlock = 0; iBlock < blockCount; ++iBlock) {
			const u0_t							loadBlock						= *(const u0_t*)&gameStateBytes[iByteOffset++];
			if(loadBlock) {
				if_fail_fef(BoardBlocks[iBlock]->resize(GameState.BlockSize, {}), "Out of memory? Board size: {%u, %u}", GameState.BlockSize.x, GameState.BlockSize.y);
				memcpy(BoardBlocks[iBlock]->View.begin(), &gameStateBytes[iByteOffset], BoardBlocks[iBlock]->View.size());
				iByteOffset							+= BoardBlocks[iBlock]->View.size();
			}
		}
		if(GameState.Blast)
			return 1;
		if(GameState.Time.Count)
			return 2;
		return 0;
	}
}

::llc::err_t									btl::SMineBack::GetCell				(const ::llc::n2<uint32_t> & cellCoord, ::btl::SMineBackCell ** out_cell)			{
	if_true_fef(cellCoord.x > GameState.BoardSize.x || cellCoord.y > GameState.BoardSize.y, "Invalid cell: %u, %u. Max: %u, %u.", cellCoord.x, cellCoord.y, GameState.BoardSize.x, GameState.BoardSize.y);
	if(false == GameState.BlockBased)
		*out_cell										= &Board[cellCoord.y][cellCoord.x];
	else {
		const ::llc::n2<uint32_t>						cellBlock							= ::getBlockFromCoord(cellCoord, GameState.BlockSize);
		const ::llc::n2<uint32_t>						cellPosition						= ::getLocalCoordFromCoord(cellCoord, GameState.BlockSize);
		const ::llc::n2<uint32_t>						blockCount							= ::getBlockCount(GameState.BoardSize, GameState.BlockSize);
		const uint32_t										blockIndex							= cellBlock.y * blockCount.x + cellBlock.x;
		if(0 == BoardBlocks[blockIndex])
			BoardBlocks[blockIndex]->resize(GameState.BlockSize, {});
		*out_cell										= &(*BoardBlocks[blockIndex])[cellPosition.y][cellPosition.x];
	}
	return 0;
}

::llc::err_t									btl::SMineBack::GetCell				(const ::llc::n2<uint32_t> & cellCoord, const ::btl::SMineBackCell ** out_cell)		const	{
	if_true_fef(cellCoord.x > GameState.BoardSize.x || cellCoord.y > GameState.BoardSize.y, "Invalid cell: %u, %u. Max: %u, %u.", cellCoord.x, cellCoord.y, GameState.BoardSize.x, GameState.BoardSize.y);
	if(false == GameState.BlockBased)
		*out_cell										= &Board[cellCoord.y][cellCoord.x];
	else {
		const ::llc::n2<uint32_t>						cellBlock							= ::getBlockFromCoord(cellCoord, GameState.BlockSize);
		const ::llc::n2<uint32_t>						cellPosition						= ::getLocalCoordFromCoord(cellCoord, GameState.BlockSize);
		const ::llc::n2<uint32_t>						blockCount							= ::getBlockCount(GameState.BoardSize, GameState.BlockSize);
		const uint32_t										blockIndex							= cellBlock.y * blockCount.x + cellBlock.x;
		*out_cell										= (0 == BoardBlocks[blockIndex]) ? 0 : &(*BoardBlocks[blockIndex])[cellPosition.y][cellPosition.x];
	}
	return 0;
}

