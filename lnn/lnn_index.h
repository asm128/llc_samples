#include "llc_index.h"

#ifndef LNN_INDEX_H_261205
#define LNN_INDEX_H_261205

stct SLNNIndex {
	::llc::u0_t			Level	= 0;
	::llc::aobj<::llc::vcst_t>	Items	= {};
	::llc::aobj<::llc::SWordIndices>	Words	= {};
};

::llc::err_t	lnnIndexSave		(::llc::au0_t & output, cnst SLNNIndex & index);
::llc::err_t	lnnIndexLoad		(::llc::vcu0_t & input, SLNNIndex & index);
::llc::err_t	lnnIndexFileSave	(::llc::vcst_t path, cnst SLNNIndex & index);
::llc::err_t	lnnIndexFileLoad	(::llc::vcst_t path, ::llc::au0_t & inputStorage, SLNNIndex & index);

#endif // LNN_INDEX_H_261205
