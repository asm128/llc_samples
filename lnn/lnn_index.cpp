#include "lnn_index.h"

#include "llc_apod_serialize.h"
#include "llc_file.h"

::llc::err_t	lnnIndexSave		(::llc::au0_t & output, cnst SLNNIndex & index) {
	if_fail_fe(output.clear());
	if_fail_fe(::llc::savePOD(output, index.Level));
	if_fail_fe(::llc::savePOD(output, index.Items.size()));
	if_fail_fe(index.Items.for_each([&output](cnst ::llc::vcst_t & item) -> ::llc::err_t { rtrn ::llc::saveView(output, item); }));
	if_fail_fe(::llc::savePOD(output, index.Words.size()));
	if_fail_fe(index.Words.for_each([&output, &index](cnst ::llc::SWordIndices & word) -> ::llc::err_t {
		if_true_fef(word.Indices.size() > index.Items.size(), "Word:%.*s. Postings:%u. Items:%u.", LLC_VIEW_ARGS(word.Text), word.Indices.size(), index.Items.size());
		if_fail_fe(word.Indices.for_each([&index, &word](cnst ::llc::u2_t & iItem) -> ::llc::err_t {
			if_true_fef(iItem >= index.Items.size(), "Word:%.*s. Posting:%u. Items:%u.", LLC_VIEW_ARGS(word.Text), iItem, index.Items.size());
			rtrn 0;
		}));
		if_fail_fe(::llc::saveView(output, ::llc::vcst_t{word.Text.begin(), word.Text.size()}));
		rtrn ::llc::saveView(output, ::llc::vcu2_t{word.Indices.begin(), word.Indices.size()});
	}));
	rtrn 0;
}

::llc::err_t	lnnIndexLoad		(::llc::vcu0_t & input, SLNNIndex & index) {
	SLNNIndex loaded = {};
	::llc::u2_t itemCount = 0, wordCount = 0;
	if_fail_fe(::llc::loadPOD(input, loaded.Level));
	if_fail_fe(::llc::loadPOD(input, itemCount));
	if_true_fef(itemCount > input.size(), "Index items:%u. Bytes:%u.", itemCount, input.size());
	if_fail_fe(loaded.Items.resize(itemCount));
	if_fail_fe(loaded.Items.for_each([&input](::llc::vcst_t & item) -> ::llc::err_t { rtrn ::llc::loadView(input, item); }));
	if_fail_fe(::llc::loadPOD(input, wordCount));
	if_true_fef(wordCount > input.size(), "Index words:%u. Bytes:%u.", wordCount, input.size());
	if_fail_fe(loaded.Words.resize(wordCount));
	if_fail_fe(loaded.Words.for_each([&input, itemCount](::llc::SWordIndices & word) -> ::llc::err_t {
		::llc::vcst_t text = {};
		::llc::vcu2_t postings = {};
		if_fail_fe(::llc::loadView(input, text));
		if_fail_fe(::llc::loadView(input, postings));
		if_true_fef(postings.size() > itemCount, "Word:%.*s. Postings:%u. Items:%u.", LLC_VIEW_ARGS(text), postings.size(), itemCount);
		if_fail_fe(postings.for_each([itemCount, text](cnst ::llc::u2_t & iItem) -> ::llc::err_t {
			if_true_fef(iItem >= itemCount, "Word:%.*s. Posting:%u. Items:%u.", LLC_VIEW_ARGS(text), iItem, itemCount);
			rtrn 0;
		}));
		word.Text = text;
		word.Indices = postings;
		rtrn 0;
	}));
	if_true_fef(input.size(), "Index trailing bytes:%u.", input.size());
	index = ::std::move(loaded);
	rtrn 0;
}

::llc::err_t	lnnIndexFileSave	(::llc::vcst_t path, cnst SLNNIndex & index) {
	::llc::au0_t output = {};
	if_fail_fef(::lnnIndexSave(output, index), "Index:%.*s.", LLC_VIEW_ARGS(path));
	rtrn ::llc::fileFromMemory(path, output);
}

::llc::err_t	lnnIndexFileLoad	(::llc::vcst_t path, ::llc::au0_t & inputStorage, SLNNIndex & index) {
	if_fail_fef(::llc::fileToMemory(path, inputStorage), "Index:%.*s.", LLC_VIEW_ARGS(path));
	::llc::vcu0_t input = inputStorage;
	rtrn ::lnnIndexLoad(input, index);
}
