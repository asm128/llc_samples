#include "llc_image.h"
#include "llc_aobj_pobj.h"
#include "llc_ptr_obj.h"

LLC_USING_TYPEINT();

#ifndef BTL_MINESWEEPER_H_20398423
#define BTL_MINESWEEPER_H_20398423

namespace btl
{
#pragma pack(push, 1)	// 0.5 would be much better, but I suppose this will do as it isn't even necessary for our small struct
	// Holds the state for a single cell
	struct SMineBackCell {
		bool												Show					: 1;
		bool												Mine					: 1;
		bool												Flag					: 1;
		bool												What					: 1;
		bool												Boom					: 1;
	};

	struct SMineBackState {
		::llc::range<uint64_t>								Time					= {};
		::llc::n2<uint32_t>							BlastCoord				= {(uint32_t)-1, (uint32_t)-1};
		::llc::n2<uint32_t>							BoardSize				= {32, 32};	// Note that it's quite easy to hit stack overflow with more than 20 x 20 cells per block
		::llc::n2<uint32_t>							BlockSize				= {16, 16};	// Note that it's quite easy to hit stack overflow with more than 20 x 20 cells per block
		uint32_t											MineCount				= 10;
		//char												PlayerId[127]			= {};
		bool												Blast					: 1;
		bool												BlockBased				: 1;

															SMineBackState			() : Blast(false), BlockBased(true) {}		// it's faster to initialize these now than check if they're false by default
	};
	//static constexpr const size_t asdsasdasdjnwlef = sizeof(SMineBackState);
#pragma pack(pop)

	// Holds the board state
	struct SMineBack {
		::llc::img<::btl::SMineBackCell>					Board					;	// Single-block board mode (deprecated)
		::btl::SMineBackState								GameState				= {};


		::llc::apobj<::llc::img<::btl::SMineBackCell>>
															BoardBlocks				;	// New implementation with support for large boards.

		::llc::err_t										GetCell					(const ::llc::n2<uint32_t> & cellCoord, ::btl::SMineBackCell ** out_cell);					// These functions return the cell
		::llc::err_t										GetCell					(const ::llc::n2<uint32_t> & cellCoord, const ::btl::SMineBackCell ** out_cell)	const;	// These functions return the cell

		::llc::err_t										GetMines				(::llc::view_bit<uint64_t> & out_Cells)	const;	// These functions return the amount of mines in the board.
		::llc::err_t										GetFlags				(::llc::view_bit<uint64_t> & out_Cells)	const;	// These functions return the amount of flags in the board.
		::llc::err_t										GetHolds				(::llc::view_bit<uint64_t> & out_Cells)	const;	// These functions return the amount of holds in the board.
		::llc::err_t										GetShows				(::llc::view_bit<uint64_t> & out_Cells)	const;	// These functions return the amount of hides in the board.
		::llc::err_t										GetHints				(::llc::grid<uint8_t> & out_Cells)	const;	// These functions return the amount of hints in the board.
		::llc::err_t										GetBlast				(::llc::n2<uint32_t> & out_coord)	const;	// Returns 1 if blast was found, 0 if not.

		::llc::err_t										Flag					(const ::llc::n2<uint32_t> cell);	// Set/Clear a flag on a given tile
		::llc::err_t										Hold					(const ::llc::n2<uint32_t> cell);	// Set/Clear a question mark on a given tile
		::llc::err_t										Step					(const ::llc::n2<uint32_t> cell);	// Step on a given tile
		::llc::err_t										Start					(const ::llc::n2<uint32_t> boardMetrics, const uint32_t mineCount);	// Start a new game with a board of boardMetrics size and mineCount mine count.

		::llc::err_t										Save					(::llc::array_pod<u0_t> & bytes);	// Write game state to array
		::llc::err_t										Load					(::llc::vcu0_t		bytes);	// Read game state from view


	};
} // namespace

#endif // BTL_MINESWEEPER_H_20398423
