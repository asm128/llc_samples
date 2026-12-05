#include "application.h"

#include "llc_app_impl.h"
#include "llc_file.h"
#include "llc_gui_control_list.h"
#include "llc_label.h"
#include "llc_runtime.h"
#include "llc_string_compose.h"
#include "llc_system_key.h"
#include <climits>

#define LNN_TITLE "Lightning Neural Network"

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LNN_TITLE)

sttc ::llc::err_t lnnIndexChildPath(::llc::vcst_t rootPath, ::llc::u0_t level, ::llc::u2_t index, ::llc::string & path) {
	if_true_fef(rootPath.size() < 4, "Index path:%.*s.", LLC_VIEW_ARGS(rootPath));
	::llc::vcst_t prefix = {};
	if_fail_fe(rootPath.slice(prefix, 0, rootPath.size() - 4));
	path.clear();
	rtrn ::llc::append_strings(path, prefix, ".l", ::llc::str(level), ".", ::llc::str(index), ".lli");
}

sttc ::llc::err_t lnnIndexCreate(SApplication & app, ::llc::vcst_t targetPath) {
	app.IndexStage = LNN_INDEX_STAGE_SOURCE_LIST;
	app.IndexCurrentPath = app.IndexSource;
	app.IndexCurrentOffset = 0;
	app.IndexLastWritten.clear();
	app.IndexWrittenCount = 0;
	::llc::aobj<::llc::string> allFiles = {}, inputFiles = {};
	if_fail_fef(::llc::pathList(app.IndexSource, allFiles), "Index source:%.*s.", LLC_VIEW_ARGS(app.IndexSource));
	cnst ::llc::err_t inputsSelected = allFiles.for_each([&](cnst ::llc::string & path) -> ::llc::err_t {
		::llc::vcst_t ending = {};
		if(path.size() >= 4)
			if_fail_fe(path.slice(ending, path.size() - 4));
		if(ending != ".lli")
			rtrn inputFiles.push_back(path);
		rtrn 0;
	});
	if_fail_fe(inputsSelected);
	if_true_fef(!inputFiles.size(), "Index source contains no input files:%.*s.", LLC_VIEW_ARGS(app.IndexSource));

	::llc::aobj<SIndexChunk> chunks = {};
	::llc::au0_t prefix = {};
	cnst ::llc::err_t chunksBuilt = inputFiles.for_each([&](cnst ::llc::string & path) -> ::llc::err_t {
		app.IndexStage = LNN_INDEX_STAGE_INPUT_SIZE;
		app.IndexCurrentPath = path;
		app.IndexCurrentOffset = 0;
		cnst ::llc::s3_t length = ::llc::fileSize(path);
		if_true_fef(length < 0, "Index input:%.*s.", LLC_VIEW_ARGS(path));
		app.IndexStage = LNN_INDEX_STAGE_INPUT_CLASSIFY;
		::llc::CGI_MEDIA_TYPE mediaType = ::llc::CGI_MEDIA_TYPE_APPLICATION_OCTET_STREAM;
		if_fail_fe(prefix.clear());
		if(length)
			if_fail_fef(::llc::fileToMemory(path, prefix, (::llc::u2_t)::llc::min((::llc::u3_t)8192, (::llc::u3_t)length)), "Index classification input:%.*s.", LLC_VIEW_ARGS(path));
		if_fail_fe(::llc::cgiMediaTypeDetect(mediaType, path, prefix));
		::llc::vcst_t relative = path;
		cnst ::llc::u2_t relativeOffset = app.IndexSource.size() + (app.IndexSource.size() && (app.IndexSource[app.IndexSource.size() - 1] == '/' || app.IndexSource[app.IndexSource.size() - 1] == '\\') ? 0 : 1);
		if(path.size() > relativeOffset)
			if_fail_fe(path.slice(relative, relativeOffset));
		::llc::u3_t offset = 0;
		while(offset < (::llc::u3_t)length) {
			SIndexChunk chunk = {};
			chunk.Path = path;
			chunk.Offset = offset;
			chunk.Size = (::llc::u2_t)::llc::min((::llc::u3_t)LNN_INDEX_CHUNK_BYTES, (::llc::u3_t)length - offset);
			chunk.MediaType = mediaType;
			if_fail_fe(::llc::append_strings(chunk.Item, relative, "@", ::llc::str(chunk.Offset), "+", ::llc::str(chunk.Size)));
			if_fail_fe(chunks.push_back(chunk));
			if(offset + chunk.Size >= (::llc::u3_t)length)
				break;
			offset += chunk.Size - LNN_INDEX_CHUNK_OVERLAP;
		}
		rtrn 0;
	});
	if_fail_fe(chunksBuilt);
	if_true_fef(!chunks.size(), "Index source contains no bytes:%.*s.", LLC_VIEW_ARGS(app.IndexSource));

	cnst ::llc::u2_t leafCount = (chunks.size() + LNN_INDEX_LEAF_ITEMS - 1) / LNN_INDEX_LEAF_ITEMS;
	cnst ::llc::u2_t routeCount = (leafCount + LNN_INDEX_ROUTE_ITEMS - 1) / LNN_INDEX_ROUTE_ITEMS;
	::llc::aobj<::llc::string> leafPaths = {}, routePaths = {};
	if_fail_fe(leafPaths.resize(leafCount));
	if_fail_fe(routePaths.resize(routeCount));
	app.IndexStage = LNN_INDEX_STAGE_OUTPUT_PATH;
	app.IndexCurrentPath = targetPath;
	if_fail_fe(leafPaths.enumerate([&](::llc::u2_t iLeaf, ::llc::string & path) -> ::llc::err_t { rtrn ::lnnIndexChildPath(targetPath, 0, iLeaf, path); }));
	if_fail_fe(routePaths.enumerate([&](::llc::u2_t iRoute, ::llc::string & path) -> ::llc::err_t { rtrn ::lnnIndexChildPath(targetPath, 1, iRoute, path); }));
	cnst auto pathAvailable = [&](cnst ::llc::string & path) -> ::llc::err_t {
		app.IndexStage = LNN_INDEX_STAGE_OUTPUT_PATH;
		app.IndexCurrentPath = path;
		cnst ::llc::err_t existing = allFiles.find([&](cnst ::llc::string & existingPath) { rtrn existingPath == path; });
		if_true_fef(0 <= existing, "Index output already exists:%.*s.", LLC_VIEW_ARGS(path));
		rtrn 0;
	};
	if_fail_fe(pathAvailable(::llc::string{targetPath}));
	if_fail_fe(leafPaths.for_each(pathAvailable));
	if_fail_fe(routePaths.for_each(pathAvailable));

	::llc::string bytes = {};
	::llc::u2_t chunkBase = 0, iLeaf = 0;
	while(chunkBase < chunks.size()) {
		cnst ::llc::u2_t itemCount = ::llc::min(LNN_INDEX_LEAF_ITEMS, chunks.size() - chunkBase);
		::llc::SWordIndex leaf = {};
		app.IndexStage = LNN_INDEX_STAGE_LEAF_BUILD;
		app.IndexCurrentPath = leafPaths[iLeaf];
		app.IndexCurrentOffset = chunks[chunkBase].Offset;
		leaf.Level = 0;
		if_fail_fe(leaf.Items.resize(itemCount));
		if_fail_fe(leaf.Items.enumerate([&](::llc::u2_t iItem, ::llc::vcst_t & item) -> ::llc::err_t {
			item = {chunks[chunkBase + iItem].Item.begin(), chunks[chunkBase + iItem].Item.size()};
			rtrn 0;
		}));
		::llc::SWordDictData cache = {};
		cnst ::llc::err_t leafBuilt = ::llc::wordDictBuild(cache, leaf.Words, itemCount, [&](::llc::u2_t iItem, ::llc::u2_t & itemIndex, ::llc::aobj<::llc::vcst_t> & views) -> ::llc::err_t {
			cnst SIndexChunk & chunk = chunks[chunkBase + iItem];
			app.IndexStage = LNN_INDEX_STAGE_INPUT_READ;
			app.IndexCurrentPath = chunk.Path;
			app.IndexCurrentOffset = chunk.Offset;
			if_fail_fe(bytes.clear());
			if_fail_fef(::llc::fileToMemory(chunk.Path, bytes, chunk.Size, chunk.Offset), "Index input:%.*s. Offset:%llu.", LLC_VIEW_ARGS(chunk.Path), chunk.Offset);
			cnst ::llc::vcst_t chunkText = {bytes.begin(), bytes.size()};
			app.IndexStage = LNN_INDEX_STAGE_INPUT_WORDS;
			cnst bool text = ::llc::cgiMediaTypeIsText(chunk.MediaType);
			if_fail_fe(bytes.for_each([text](char & character) -> ::llc::err_t {
				if((::llc::u0_t)character <= ' ' || (!text && (::llc::u0_t)character > '~'))
					character = ' ';
				rtrn 0;
			}));
			itemIndex = iItem;
			if_fail_fe(::llc::split(chunkText, ' ', views));
			if_fail_fe(views.push_back(chunk.Item));
			rtrn views.push_back(::llc::cgiMediaTypeName(chunk.MediaType));
		}, {});
		if_fail_fe(leafBuilt);
		app.IndexStage = LNN_INDEX_STAGE_LEAF_SAVE;
		app.IndexCurrentPath = leafPaths[iLeaf];
		if_fail_fef(::llc::wordIndexFileSave(leafPaths[iLeaf], leaf), "Leaf:%u.", iLeaf);
		app.IndexLastWritten = leafPaths[iLeaf];
		++app.IndexWrittenCount;
		chunkBase += itemCount;
		++iLeaf;
	}

	cnst auto buildParents = [&](cnst ::llc::aobj<::llc::string> & childPaths, ::llc::u0_t level, ::llc::u2_t groupSize, cnst ::llc::aobj<::llc::string> & outputPaths) -> ::llc::err_t {
		::llc::au0_t childStorage = {};
		::llc::u2_t childBase = 0, iOutput = 0;
		while(childBase < childPaths.size()) {
			cnst ::llc::u2_t itemCount = ::llc::min(groupSize, childPaths.size() - childBase);
			::llc::SWordIndex parent = {}, child = {};
			app.IndexStage = 1 == level ? LNN_INDEX_STAGE_ROUTE_BUILD : LNN_INDEX_STAGE_ROOT_BUILD;
			app.IndexCurrentPath = outputPaths[iOutput];
			app.IndexCurrentOffset = 0;
			parent.Level = level;
			if_fail_fe(parent.Items.resize(itemCount));
			if_fail_fe(parent.Items.enumerate([&](::llc::u2_t iItem, ::llc::vcst_t & item) -> ::llc::err_t {
				::llc::vcst_t filename = {};
				if_fail_fe(::llc::pathFilename(childPaths[childBase + iItem], filename));
				item = filename;
				rtrn 0;
			}));
			::llc::SWordDictData cache = {};
			cnst ::llc::err_t parentBuilt = ::llc::wordDictBuild(cache, parent.Words, itemCount, [&](::llc::u2_t iItem, ::llc::u2_t & itemIndex, ::llc::aobj<::llc::vcst_t> & views) -> ::llc::err_t {
				app.IndexStage = LNN_INDEX_STAGE_CHILD_LOAD;
				app.IndexCurrentPath = childPaths[childBase + iItem];
				if_fail_fef(::llc::wordIndexFileLoad(childPaths[childBase + iItem], childStorage, child), "Index child:%.*s.", LLC_VIEW_ARGS(childPaths[childBase + iItem]));
				itemIndex = iItem;
				rtrn child.Words.for_each([&views](cnst ::llc::SWordIndices & word) -> ::llc::err_t { rtrn views.push_back(word.Text); });
			}, {});
			if_fail_fe(parentBuilt);
			app.IndexStage = 1 == level ? LNN_INDEX_STAGE_ROUTE_SAVE : LNN_INDEX_STAGE_ROOT_SAVE;
			app.IndexCurrentPath = outputPaths[iOutput];
			if_fail_fef(::llc::wordIndexFileSave(outputPaths[iOutput], parent), "Index level:%u. Item:%u.", level, iOutput);
			app.IndexLastWritten = outputPaths[iOutput];
			++app.IndexWrittenCount;
			childBase += itemCount;
			++iOutput;
		}
		rtrn 0;
	};
	if_fail_fe(buildParents(leafPaths, 1, LNN_INDEX_ROUTE_ITEMS, routePaths));
	::llc::aobj<::llc::string> rootPath = {::llc::string{targetPath}};
	if_fail_fe(buildParents(routePaths, 2, routePaths.size(), rootPath));
	app.IndexPath = targetPath;
	app.IndexChunkCount = chunks.size();
	app.IndexLeafCount = leafCount;
	app.IndexRouteCount = routeCount;
	rtrn 0;
}

sttc ::llc::err_t lnnFolderRowsRefresh(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	rtrn app.FolderRows.enumerate([&](::llc::u2_t iRow, ::llc::cid_t & row) -> ::llc::err_t {
		cnst ::llc::cid_t check = app.FolderChecks[iRow];
		cnst ::llc::u2_t iEntry = iRow ? app.FolderOffset + iRow - 1 : 0;
		cnst bool visible = 0 == iRow || iEntry < app.FolderEntries.Name.size();
		cnst bool folder = visible && iRow && app.FolderEntries.Info[iEntry].Folder;
		cnst bool selected = app.FolderMode == LNN_FOLDER_MODE_OPEN && visible && iRow && !folder && app.FolderSelection[iEntry];
		gui.Controls.SetHidden(row, !visible);
		gui.Controls.SetHidden(check, app.FolderMode != LNN_FOLDER_MODE_OPEN || !visible || !iRow || folder);
		gui.Controls.SetSelected(row, selected);
		gui.Controls.SetSelected(check, selected);
		if_fail_fe(::llc::controlTextSet(gui, check, selected ? ::llc::vcst_t{"X"} : ::llc::vcst_t{}));
		if(!visible)
			rtrn 0;
		::llc::vcst_t label = iRow ? app.FolderEntries.Name[iEntry] : ::llc::vcst_t{".."};
		if_fail_fe(label.slice(label, 0, ::llc::min(label.size(), (::llc::u2_t)48)));
		rtrn ::llc::controlTextSet(gui, row, ::llc::label{label});
	});
}

sttc ::llc::err_t lnnFolderOpen(SApplication & app, ::llc::vcst_t path) {
	::llc::string absolute = {};
	if_fail_fe(::llc::pathAbsolute(path, absolute));
	app.FolderPath = absolute;
	if_fail_fe(::llc::pathList(app.FolderEntries, app.FolderPath, [] (bool folder, ::llc::vcst_c &) -> ::llc::err_t { rtrn folder ? 2 : 0; }));
	if_fail_fe(app.FolderSelection.resize(app.FolderEntries.Name.size()));
	app.FolderSelection.fill(0);
	app.FolderOffset = 0;
	if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TITLE], ::llc::label{app.FolderPath}));
	rtrn ::lnnFolderRowsRefresh(app);
}

sttc ::llc::err_t lnnStateOpen(SApplication & app, ::llc::vcst_t path) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::err_t existing = app.StateFiles.find([&](cnst ::llc::pobj<SNeuralStateFile> & state) { rtrn state->Path == path; });
	if(existing >= 0) {
		gui.Controls.SetHidden(app.StateViewports[existing].IdControl, false);
		rtrn ::llc::viewportActivate(gui, app.Desktop, app.StateViewports, (::llc::u0_t)existing);
	}
	::llc::pobj<SNeuralStateFile> state = {};
	if_null_fe(state.create());
	state->Path = path;
	if_fail_fef(::llc::fileToMemory(state->Path, state->Bytes), "Failed to load neural state: %.*s.", LLC_VIEW_ARGS(path));
	::llc::vcst_t ending = {};
	if(path.size() >= 4)
		if_fail_fe(path.slice(ending, path.size() - 4));
	if(ending == ".lli") {
		::llc::vcu0_t input = state->Bytes;
		if_fail_fef(::llc::wordIndexLoad(input, state->Index), "Failed to load index: %.*s.", LLC_VIEW_ARGS(path));
		state->IsIndex = true;
	}
	cnst ::llc::err_t iState = app.StateFiles.push_back(state);
	if_fail_fe(iState);
	cnst ::llc::err_t iViewport = app.StateViewports.push_back({});
	if(iViewport < 0) {
		app.StateFiles.pop_back();
		rtrn iViewport;
	}
	::llc::SViewport & viewport = app.StateViewports[iViewport];
	if_fail_fe(::llc::viewportInitialize(gui, viewport));
	if_fail_fe(::llc::controlSetParent(gui, viewport.IdControl, app.Desktop));
	::llc::SControlPlacement & placement = gui.Controls.Placement[viewport.IdControl];
	cnst ::llc::u2_t column = (::llc::u2_t)iViewport % 3;
	cnst ::llc::u2_t row = ((::llc::u2_t)iViewport / 3) % 3;
	placement.Area = {{(::llc::s1_t)(32 + column * 360), (::llc::s1_t)(88 + row * 220)}, {340, 206}};
	gui.Controls.Placement[viewport.IdControls[::llc::VIEWPORT_CONTROL_TARGET]].Area.Size = {336, 174};
	viewport.UnfoldedSize = placement.Area.Size;
	::llc::vcst_t filename = {};
	if_fail_fe(::llc::pathFilename(path, filename));
	if_fail_fe(::llc::controlTextSet(gui, viewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE], ::llc::label{filename}));
	cnst ::llc::cid_t client = viewport.IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	SNeuralStateFile & stored = *app.StateFiles[iState];
	stored.Message = ::llc::controlCreateChild(gui, client);
	if_true_fe(stored.Message < 0);
	gui.Controls.Placement[stored.Message].Area = {{8, 8}, {320, 120}};
	gui.Controls.Text[stored.Message].Align = ::llc::ALIGN_CENTER;
	::llc::astsc_t<128> message = {};
	cnst ::llc::err_t messageLength = stored.IsIndex
		? ::llc::sprintf_s(message.Storage, "INDEX LEVEL %u\n%u ITEMS\n%u WORDS", stored.Index.Level, stored.Index.Items.size(), stored.Index.Words.size())
		: ::llc::sprintf_s(message.Storage, "NEURAL STATE\n%u BYTES\nLAYER DECODER REQUIRES THE STATE CONTRACT", stored.Bytes.size());
	if_fail_fe(messageLength);
	if_fail_fe(::llc::controlTextSet(gui, stored.Message, ::llc::label{{message.Storage, (::llc::u2_t)messageLength}}));
	if_fail_fe(::llc::controlMetricsInvalidate(gui, viewport.IdControl));
	rtrn ::llc::viewportActivate(gui, app.Desktop, app.StateViewports, (::llc::u0_t)iViewport);
}

sttc ::llc::err_t lnnOpenSelected(SApplication & app) {
	::llc::u2_t opened = 0;
	if_fail_fe(app.FolderSelection.enumerate([&](::llc::u2_t iEntry, ::llc::u0_t & selected) -> ::llc::err_t {
		if(!selected || app.FolderEntries.Info[iEntry].Folder)
			rtrn 0;
		::llc::string path = {};
		if_fail_fe(::llc::pathNameCompose(app.FolderPath, app.FolderEntries.Name[iEntry], path));
		if_fail_fe(::lnnStateOpen(app, path));
		++opened;
		rtrn 0;
	}));
	if(!opened)
		rtrn ::llc::controlTextSet(*app.Framework.GUI, app.Status, "Select one or more neural-state files.");
	app.Framework.GUI->Controls.SetHidden(app.Folder.IdControl, true);
	::llc::astsc_t<96> status = {};
	cnst ::llc::err_t statusLength = ::llc::sprintf_s(status.Storage, "Opened %u neural-state file%s.", opened, 1 == opened ? "" : "s");
	if_fail_fe(statusLength);
	rtrn ::llc::controlTextSet(*app.Framework.GUI, app.Status, ::llc::label{{status.Storage, (::llc::u2_t)statusLength}});
}

sttc ::llc::err_t lnnIndexPrompt(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	app.IndexSource = app.FolderPath;
	gui.Controls.SetHidden(app.Folder.IdControl, true);
	if_fail_fe(app.IndexName.SetText(gui, "wikipedia.lli"));
	if_fail_fe(app.IndexName.Edit(gui, true));
	gui.Controls.SetHidden(app.IndexName.VirtualKeyboard.IdRoot, true);
	gui.Controls.SetHidden(app.IndexBuild, false);
	if_fail_fe(::llc::controlToFront(gui, app.IndexName.IdRoot));
	if_fail_fe(::llc::controlToFront(gui, app.IndexBuild));
	rtrn ::llc::controlTextSet(gui, app.Status, "Enter a new .lli filename in the selected source folder, then press CREATE or Enter.");
}

sttc ::llc::err_t lnnIndexBuild(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::llc::vcst_t filename = {};
	if(!app.IndexName.Text.size() || ::llc::failed(::llc::pathFilename(app.IndexName.Text, filename)) || filename != app.IndexName.Text || filename.size() < 5) {
		if_fail_fe(::llc::controlTextSet(gui, app.Status, "Enter a filename ending in .lli; folder separators are not accepted here."));
		rtrn 0;
	}
	::llc::vcst_t ending = {};
	if_fail_fe(filename.slice(ending, filename.size() - 4));
	if(ending != ".lli") {
		if_fail_fe(::llc::controlTextSet(gui, app.Status, "The index filename must end in .lli."));
		rtrn 0;
	}
	::llc::string targetPath = {};
	if_fail_fe(::llc::pathNameCompose(app.IndexSource, filename, targetPath));
	if_fail_fe(::llc::controlTextSet(gui, app.Status, "Building index batches..."));
	cnst ::llc::err_t created = ::lnnIndexCreate(app, targetPath);
	if(::llc::failed(created)) {
		::llc::vcst_t currentName = app.IndexCurrentPath, lastName = "none";
		(void)::llc::pathFilename(app.IndexCurrentPath, currentName);
		if(app.IndexLastWritten.size())
			(void)::llc::pathFilename(app.IndexLastWritten, lastName);
		::llc::astsc_t<512> status = {};
		cnst ::llc::err_t statusLength = ::llc::sprintf_s(status.Storage, "FAILED %s: %.*s @%llu; error %i. KEPT %u complete .lli file%s; last %.*s.", ::llc::get_value_label(app.IndexStage).begin(), LLC_VIEW_ARGS(currentName), app.IndexCurrentOffset, created, app.IndexWrittenCount, 1 == app.IndexWrittenCount ? "" : "s", LLC_VIEW_ARGS(lastName));
		if_fail_fe(statusLength);
		if_fail_fe(::llc::controlTextSet(gui, app.Status, ::llc::label{{status.Storage, (::llc::u2_t)statusLength}}));
		rtrn 0;
	}
	if_fail_fe(app.IndexName.Edit(gui, false));
	gui.Controls.SetHidden(app.IndexBuild, true);
	if_fail_fe(::lnnStateOpen(app, app.IndexPath));
	::llc::astsc_t<256> status = {};
	cnst ::llc::err_t statusLength = ::llc::sprintf_s(status.Storage, "Created %s: %u chunks -> %u leaf indices -> %u route indices -> root.", filename.begin(), app.IndexChunkCount, app.IndexLeafCount, app.IndexRouteCount);
	if_fail_fe(statusLength);
	rtrn ::llc::controlTextSet(gui, app.Status, ::llc::label{{status.Storage, (::llc::u2_t)statusLength}});
}

sttc ::llc::err_t lnnFolderSetup(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(::llc::viewportInitialize(gui, app.Folder));
	if_fail_fe(::llc::controlSetParent(gui, app.Folder.IdControl, app.Desktop));
	gui.Controls.Placement[app.Folder.IdControl].Area = {{24, 76}, {620, 570}};
	gui.Controls.Placement[app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TARGET]].Area.Size = {616, 538};
	app.Folder.UnfoldedSize = gui.Controls.Placement[app.Folder.IdControl].Area.Size;
	cnst ::llc::cid_t client = app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	::llc::vcst_t labels[LNN_FOLDER_ROW_COUNT] = {};
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 22};
	row.Border = {1, 1, 1, 1};
	row.Margin = {3, 1, 32, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, labels, client, row, ::llc::ALIGN_CENTER_LEFT, app.FolderRows));
	if_fail_fe(app.FolderRows.enumerate([&](::llc::u2_t, ::llc::cid_t & idRow) -> ::llc::err_t {
		cnst ::llc::cid_t check = ::llc::controlCreateChild(gui, idRow);
		if_true_fe(check < 0);
		gui.Controls.Placement[check].Area.Size = {24, 20};
		gui.Controls.Placement[check].Align = ::llc::ALIGN_TOP_RIGHT;
		gui.Controls.Text[check].Align = ::llc::ALIGN_CENTER;
		rtrn app.FolderChecks.push_back(check);
	}));
	app.OpenSelected = ::llc::controlCreateChild(gui, client);
	if_true_fe(app.OpenSelected < 0);
	gui.Controls.Placement[app.OpenSelected].Area = {{12, 10}, {180, 30}};
	gui.Controls.Placement[app.OpenSelected].Align = ::llc::ALIGN_BOTTOM_RIGHT;
	gui.Controls.Text[app.OpenSelected].Align = ::llc::ALIGN_CENTER;
	if_fail_fe(::llc::controlTextSet(gui, app.OpenSelected, ::llc::get_value_label(app.FolderMode)));
	::llc::string initialFolder = {};
	if_fail_fe(::llc::pathAbsolute(".", initialFolder));
	if_fail_fe(::lnnFolderOpen(app, initialFolder));
	gui.Controls.SetHidden(app.Folder.IdControl, true);
	rtrn ::llc::controlMetricsInvalidate(gui, app.Folder.IdControl);
}

sttc ::llc::err_t lnnSetup(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	app.Desktop = ::llc::controlCreate(gui);
	if_true_fe(app.Desktop < 0);
	gui.Controls.Draw[app.Desktop].NoBorder = true;
	gui.Controls.Draw[app.Desktop].NoClient = true;
	gui.Controls.Constraints[app.Desktop].AttachSizeToControl = {app.Desktop, app.Desktop};
	app.Open = ::llc::controlCreateChild(gui, app.Desktop);
	app.CreateIndex = ::llc::controlCreateChild(gui, app.Desktop);
	app.Exit = ::llc::controlCreateChild(gui, app.Desktop);
	app.Status = ::llc::controlCreateChild(gui, app.Desktop);
	app.IndexBuild = ::llc::controlCreateChild(gui, app.Desktop);
	if_true_fe(app.Open < 0 || app.CreateIndex < 0 || app.Exit < 0 || app.Status < 0 || app.IndexBuild < 0);
	gui.Controls.Placement[app.Open].Area = {{18, 18}, {100, 36}};
	gui.Controls.Placement[app.CreateIndex].Area = {{130, 18}, {160, 36}};
	gui.Controls.Placement[app.Exit].Area = {{18, 18}, {100, 36}};
	gui.Controls.Placement[app.Exit].Align = ::llc::ALIGN_TOP_RIGHT;
	gui.Controls.Placement[app.Status].Area = {{304, 18}, {820, 36}};
	gui.Controls.Placement[app.IndexBuild].Area = {{780, 78}, {160, 30}};
	gui.Controls.Text[app.Open].Align = gui.Controls.Text[app.CreateIndex].Align = gui.Controls.Text[app.Exit].Align = gui.Controls.Text[app.IndexBuild].Align = ::llc::ALIGN_CENTER;
	gui.Controls.Text[app.Status].Align = ::llc::ALIGN_CENTER_LEFT;
	if_fail_fe(::llc::controlTextSet(gui, app.Open, "OPEN"));
	if_fail_fe(::llc::controlTextSet(gui, app.CreateIndex, "CREATE INDEX"));
	if_fail_fe(::llc::controlTextSet(gui, app.Exit, "EXIT"));
	if_fail_fe(::llc::controlTextSet(gui, app.IndexBuild, "CREATE"));
	gui.Controls.SetHidden(app.IndexBuild, true);
	if_fail_fe(::llc::controlTextSet(gui, app.Status, "Open neural-state files, or create a batched .lli hierarchy from a source folder."));
	if_fail_fe(::llc::inputBoxCreate(app.IndexName, gui, app.Desktop));
	app.IndexName.MaxLength = 128;
	gui.Controls.Placement[app.IndexName.IdRoot].Area = {{250, 78}, {510, 30}};
	gui.Controls.Placement[app.IndexName.IdText].Area.Size = {510, 26};
	gui.Controls.Text[app.IndexName.IdText].Align = ::llc::ALIGN_CENTER_LEFT;
	if_fail_fe(app.IndexName.Edit(gui, false));
	if_fail_fe(::lnnFolderSetup(app));
	rtrn ::llc::guiUpdateMetrics(gui, app.Framework.RootWindow.Size, false);
}

sttc ::llc::err_t lnnFolderUpdate(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if(gui.Controls.IsHidden(app.Folder.IdControl))
		rtrn 0;
	if_fail_fe(::llc::viewportUpdate(gui, *app.Framework.RootWindow.Input, app.Folder));
	if(gui.Controls.IsAction(app.Folder.IdControls[::llc::VIEWPORT_CONTROL_CLOSE])) {
		gui.Controls.SetHidden(app.Folder.IdControl, true);
		rtrn 0;
	}
	if(gui.Controls.IsAction(app.OpenSelected))
		rtrn app.FolderMode == LNN_FOLDER_MODE_INDEX ? ::lnnIndexPrompt(app) : ::lnnOpenSelected(app);
	cnst ::llc::s2_t wheel = app.Framework.RootWindow.Input->MouseCurrent.Deltas.z;
	if(wheel && ::llc::in_range(gui.CursorPos.s1(), gui.Controls.Area[app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TARGET]].Total.Global)) {
		cnst ::llc::u2_t pageSize = LNN_FOLDER_ROW_COUNT - 1;
		cnst ::llc::u2_t maxOffset = app.FolderEntries.Name.size() > pageSize ? app.FolderEntries.Name.size() - pageSize : 0;
		app.FolderOffset = wheel > 0 ? (app.FolderOffset > 5 ? app.FolderOffset - 5 : 0) : ::llc::min(maxOffset, app.FolderOffset + 5);
		if_fail_fe(::lnnFolderRowsRefresh(app));
	}
	rtrn app.FolderRows.enumerate([&](::llc::u2_t iRow, ::llc::cid_t & row) -> ::llc::err_t {
		if(gui.Controls.IsHidden(row))
			rtrn 0;
		cnst bool rowAction = gui.Controls.IsAction(row);
		if(!iRow) {
			if(!rowAction)
				rtrn 0;
			::llc::string path = {}, parent = {};
			if_fail_fe(::llc::pathNameCompose(app.FolderPath, "..", path));
			if_fail_fe(::llc::pathAbsolute(path, parent));
			rtrn ::lnnFolderOpen(app, parent);
		}
		cnst ::llc::u2_t iEntry = app.FolderOffset + iRow - 1;
		cnst bool checkAction = gui.Controls.IsAction(app.FolderChecks[iRow]);
		if(app.FolderEntries.Info[iEntry].Folder) {
			if(!rowAction)
				rtrn 0;
			::llc::string path = {};
			if_fail_fe(::llc::pathNameCompose(app.FolderPath, app.FolderEntries.Name[iEntry], path));
			rtrn ::lnnFolderOpen(app, path);
		}
		if(app.FolderMode == LNN_FOLDER_MODE_INDEX)
			rtrn 0;
		if(rowAction || checkAction) {
			app.FolderSelection[iEntry] = !app.FolderSelection[iEntry];
			rtrn ::lnnFolderRowsRefresh(app);
		}
		rtrn 0;
	});
}

sttc ::llc::err_t lnnStateViewportsUpdate(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(app.StateViewports.enumerate([&](::llc::u2_t iViewport, ::llc::SViewport & viewport) -> ::llc::err_t {
		if_fail_fe(::llc::viewportUpdate(gui, *app.Framework.RootWindow.Input, viewport));
		if(gui.Controls.IsAction(viewport.IdControls[::llc::VIEWPORT_CONTROL_CLOSE]))
			gui.Controls.SetHidden(viewport.IdControl, true);
		if(::llc::viewportIsPressed(gui, viewport))
			if_fail_fe(::llc::viewportActivate(gui, app.Desktop, app.StateViewports, (::llc::u0_t)iViewport));
		rtrn 0;
	}));
	rtrn 0;
}

sttc ::llc::err_t lnnUpdate(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if(gui.Controls.IsAction(app.Exit) || app.Framework.RootWindow.Closed)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.Framework.RootWindow.Input->KeyDown(::llc::SYSTEM_KEY_Escape)) {
		if(app.IndexName.Editing) {
			if_fail_fe(app.IndexName.Edit(gui, false));
			gui.Controls.SetHidden(app.IndexBuild, true);
			rtrn 0;
		}
		if(!gui.Controls.IsHidden(app.Folder.IdControl)) {
			gui.Controls.SetHidden(app.Folder.IdControl, true);
			rtrn 0;
		}
		rtrn ::llc::APPLICATION_STATE_EXIT;
	}
	if(gui.Controls.IsAction(app.Open)) {
		if_fail_fe(app.IndexName.Edit(gui, false));
		gui.Controls.SetHidden(app.IndexBuild, true);
		app.FolderMode = LNN_FOLDER_MODE_OPEN;
		if_fail_fe(::llc::controlTextSet(gui, app.OpenSelected, ::llc::get_value_label(app.FolderMode)));
		if_fail_fe(::lnnFolderRowsRefresh(app));
		gui.Controls.SetHidden(app.Folder.IdControl, false);
		if_fail_fe(::llc::controlToFront(gui, app.Folder.IdControl));
	}
	if(gui.Controls.IsAction(app.CreateIndex)) {
		if_fail_fe(app.IndexName.Edit(gui, false));
		gui.Controls.SetHidden(app.IndexBuild, true);
		app.FolderMode = LNN_FOLDER_MODE_INDEX;
		if_fail_fe(::llc::controlTextSet(gui, app.OpenSelected, ::llc::get_value_label(app.FolderMode)));
		if_fail_fe(::lnnFolderRowsRefresh(app));
		gui.Controls.SetHidden(app.Folder.IdControl, false);
		if_fail_fe(::llc::controlToFront(gui, app.Folder.IdControl));
		if_fail_fe(::llc::controlTextSet(gui, app.Status, "Browse to the corpus folder, then select it for indexing."));
	}
	if(app.IndexName.Editing) {
		::llc::acid processableControls = {};
		if_fail_fe(::llc::guiGetProcessableControls(gui, processableControls));
		cnst ::llc::err_t inputResult = app.IndexName.Update(gui, app.IndexName.VirtualKeyboard, app.Framework.RootWindow.EventQueue, processableControls);
		if_fail_fe(inputResult);
		if(INT_MAX == inputResult || gui.Controls.IsAction(app.IndexBuild))
			if_fail_fe(::lnnIndexBuild(app));
	}
	if_fail_fe(::lnnFolderUpdate(app));
	rtrn ::lnnStateViewportsUpdate(app);
}

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 720};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	rtrn ::lnnSetup(app);
}

::llc::err_t cleanup(SApplication & app) {
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	cnst ::llc::err_t result = ::llc::updateFramework(app.Framework);
	if(result)
		rtrn result;
	cnst ::llc::err_t resultApp = ::lnnUpdate(app);
	::llc::sleep(1);
	rtrn resultApp;
}

::llc::err_t draw(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(window.BackBuffer->Color.View.fill(::llc::SColorBGRA{16, 14, 12}));
	rtrn ::llc::guiDraw(*app.Framework.GUI, window.BackBuffer->Color.View);
}
