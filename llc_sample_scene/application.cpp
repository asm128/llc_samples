#include "application.h"
#include "llc_png.h"
#include "llc_grid_copy.h"
#include "llc_grid_scale.h"
#include "llc_encoding.h"
#include "llc_json_expression.h"
#include "llc_file.h"
#include "llc_noise.h"
#include "llc_gui_control_list.h"

// Folder rows and navigation reuse the IDE's viewport/control-list/pathList flow.
sttc ::llc::err_t folderRefresh(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	rtrn app.FolderRows.enumerate([&](::llc::u2_t i, ::llc::cid_t & row) -> ::llc::err_t {
		cnst ::llc::u2_t entry = app.FolderOffset + i;
		cnst bool visible = entry < app.FolderEntries.Name.size();
		gui.Controls.SetHidden(row, !visible);
		if(visible) if_fail_fe(::llc::controlTextSet(gui, row, app.FolderEntries.Name[entry]));
		rtrn 0;
	});
}

sttc ::llc::err_t folderOpen(::gme::SApplication & app, ::llc::vcst_t path) {
	::llc::string absolute;
	if_fail_fe(::llc::pathAbsolute(path, absolute));
	if_fail_fe(app.FolderRows.for_each([&](::llc::cid_t row) { rtrn ::llc::controlTextSet(*app.Framework.GUI, row, {}); }));
	app.FolderPath = absolute;
	if_fail_fe(::llc::pathList(app.FolderEntries, app.FolderPath, [](bool folder, ::llc::vcst_c &) -> ::llc::err_t { rtrn folder ? 2 : 0; }));
	app.FolderOffset = 0;
	if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TITLE], app.FolderPath));
	rtrn ::folderRefresh(app);
}

sttc ::llc::err_t modelOpen(::gme::SApplication & app, ::llc::vcst_t path) {
	::llc::vcst_t extension;
	if(path.size() < 4) rtrn 0;
	if_fail_fe(path.slice(extension, path.size() - 4));
	::llc::string lower = extension;
	::llc::tolower(lower);

	if(lower != ".stl" && lower != ".obj")
		rtrn ::llc::controlTextSet(*app.Framework.GUI, app.Status, "Choose an STL or OBJ model.");
	::llc::pobj<::llc::SComponentScene> scene;
	cnst ::llc::err_t loaded = scene->CreateFromFile(path);
	if(loaded < 0)
		rtrn ::llc::controlTextSet(*app.Framework.GUI, app.Status, "Model load failed. Current model preserved.");
	scene->Renderer.Cameras = app.Scene->Renderer.Cameras;
	scene->Renderer.Lights = app.Scene->Renderer.Lights;
	if(lower == ".stl") if_fail_fe(scene->Renderer.VertexColors[scene->Renderer.Nodes[scene->Components[loaded].RenderNodes[0]].VertexColor].fill(::llc::bgra{0xFFC0C0C0}));
	app.Scene = scene;
	app.Framework.GUI->Controls.SetHidden(app.Folder.IdControl, true);
	app.ModelPath = path; rtrn ::llc::controlTextSet(*app.Framework.GUI, app.Status, app.ModelPath);
}

sttc ::llc::err_t folderSetup(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	gui.SelectedFont = 7;
	gui.ThemeDefault = ::llc::ASCII_COLOR_DARKCYAN * 16 + 12;
	if_fail_fe(app.Open = ::llc::controlCreate(gui));
	gui.Controls.Placement[app.Open].Area = {{20, 20}, {90, 28}};
	if_fail_fe(::llc::controlTextSet(gui, app.Open, "Open"));
	if_fail_fe(app.Status = ::llc::controlCreate(gui));
	gui.Controls.Placement[app.Status].Area = {{120, 20}, {1000, 28}};
	if_fail_fe(::llc::controlTextSet(gui, app.Status, "Open a folder to choose a model"));
	if_fail_fe(::llc::viewportInitialize(gui, app.Folder));
	gui.Controls.Placement[app.Folder.IdControl].Area = {{24, 64}, {580, 510}};
	cnst ::llc::cid_t client = app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	gui.Controls.Placement[client].Area.Size = {572, 470};
	::llc::vcst_t navigation[] = {"..", "Previous", "Next"};
	::llc::acid nav;
	::llc::SControlPlacement placement;
	placement.Area.Size = {180, 24};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_RIGHT, navigation, client, placement, ::llc::ALIGN_CENTER, nav));
	if_fail_fe(nav.enumerate([&](::llc::u2_t i, ::llc::cid_t & id) -> ::llc::err_t {
        gui.Controls.Constraints[id] = {};
        gui.Controls.Placement[id].Area = {{::llc::s1_t(i * 180), 0}, {180, 24}};
        rtrn 0;
    }));
    app.Previous = nav[1]; app.Next = nav[2];
	app.Folder.IdDesktopElement = nav[0];
	::llc::vcst_t labels[20] = {};
	placement.Area = {{0, 28}, {0, 21}};
	placement.Margin = {3, 1, 50, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, labels, client, placement, ::llc::ALIGN_CENTER_LEFT, app.FolderRows));
	if_fail_fe(app.FolderRows.for_each([&](::llc::cid_t row) -> ::llc::err_t {
		cnst ::llc::cid_t button = ::llc::controlCreateChild(gui, row);
		if_fail_fe(button);
		gui.Controls.Placement[button].Area = {{-44, 0}, {44, 20}};
		gui.Controls.Placement[button].Align = ::llc::ALIGN_TOP_RIGHT;
		if_fail_fe(::llc::controlTextSet(gui, button, "Open"));
		rtrn app.FolderOpen.push_back(button);
	}));
	if_fail_fe(::folderOpen(app, "../llc_samples/llc_sample_scene/assets"));
	gui.Controls.SetHidden(app.Folder.IdControl, true);
	rtrn 0;
}

//#define LLC_AVOID_LOCAL_APPLICATION_MODULE_MODEL_EXECUTABLE_RUNTIME
#include "llc_app_impl.h"

LLC_DEFINE_APPLICATION_ENTRY_POINT(::gme::SApplication, "Pablo - Model scene");

::llc::err_t			cleanup		(::gme::SApplication & app)						{ return ::llc::mainWindowDestroy(app.Framework.RootWindow); }
::llc::err_t			setup		(::gme::SApplication & app)						{
	::llc::SFramework		& framework			= app.Framework;
	::llc::SWindow					& mainWindow						= framework.RootWindow;
	mainWindow.Size								= {1280, 720};
	if_true_e(::llc::failed(::llc::mainWindowCreate(mainWindow, framework.RuntimeValues.PlatformDetail, mainWindow.Input)));
	{ // Build the exit button
		::llc::SGUI										& gui								= *framework.GUI;
		gui.ColorModeDefault						= ::llc::GUI_COLOR_MODE_3D;
		gui.ThemeDefault							= ::llc::ASCII_COLOR_DARKGREEN * 16 + 7;
		app.IdExit									= ::llc::controlCreate(gui);
		::llc::SControlPlacement									& controlExit						= gui.Controls.Placement[app.IdExit];
		controlExit.Area							= {{}, {64, 20}};
		controlExit.Border							= {10, 10, 10, 10};
		controlExit.Margin							= {1, 1, 1, 1};
		controlExit.Align							= ::llc::ALIGN_BOTTOM_RIGHT;
		::llc::SControlText								& controlText						= gui.Controls.Text[app.IdExit];
		controlText.Text							= "Exit";
		controlText.Align							= ::llc::ALIGN_CENTER;
		::llc::SControlConstraints						& controlConstraints				= gui.Controls.Constraints[app.IdExit];
		controlConstraints.AttachSizeToControl		= {app.IdExit, -1};
		::llc::controlSetParent(gui, app.IdExit, -1);
	}

	// Set up main camera
	app.Scene->Renderer.Cameras.push_back(::llc::vcst_t("0"), {});
	app.Scene->Renderer.Cameras[0].Angle									= ::llc::math_pi * .25;
	app.Scene->Renderer.Cameras[0].ClipPlanes							= {.01f, 1000.0f};
	app.Scene->Renderer.Cameras[0].Position								= {200, 75, 200};
	app.Scene->Renderer.Cameras[0].Target								= {-15, 0, 0};
	app.Scene->Renderer.Cameras[0].Up									= {0, 1, 0};

	app.Scene->Renderer.Lights.push_back(::llc::vcst_t("0"), {});
	app.Scene->Renderer.Lights[0].Ambient								= ::llc::DARKGRAY;
	app.Scene->Renderer.Lights[0].Diffuse								= ::llc::GRAY;
	app.Scene->Renderer.Lights[0].Specular								= ::llc::WHITE;
	app.Scene->Renderer.Lights[0].Position								= {};
	app.Scene->Renderer.Lights[0].Direction								= {.5, .5, -.5};
	app.Scene->Renderer.Lights[0].Direction.Normalize();
	app.Scene->Renderer.Lights[0].Angle									= ::llc::math_pi * .25;
	app.Scene->Renderer.Lights[0].RangeSquared							= 10000;
	app.Scene->Renderer.Lights[0].Type									= ::llc::GLIGHT_TYPE_DIRECTIONAL;
	app.Scene->Renderer.Lights[0].Disabled								= false;

	do { if_fail_fef(app.IdModel = (::llc::cid_t)app.Scene->CreateFromFile("../llc_samples/llc_sample_scene/assets/icon_home.stl"), "%s", ""); } while(0);
	memset
		( (void*)app.Scene->Renderer.VertexColors[app.Scene->Renderer.Nodes[app.IdModel].VertexColor].begin()
		, 0xC0
		, app.Scene->Renderer.VertexColors[app.Scene->Renderer.Nodes[app.IdModel].VertexColor].size() * sizeof(uint32_t)
		);
	if_fail_fe(::folderSetup(app));
	return 0;
}

::llc::err_t			update			(::gme::SApplication & app, bool exitSignal)	{
	//::llc::STimer				timer;
	if_true_vi(::llc::APPLICATION_STATE_EXIT, exitSignal);
	::std::lock_guard sceneLock(app.LockGUI);
	{
		::std::lock_guard			lock			(app.LockRender);
		app.Framework.RootWindow.BackBuffer	= app.Offscreen;
	}
	::llc::SFramework			& framework		= app.Framework;
	if_true_vi(::llc::APPLICATION_STATE_EXIT, ::llc::APPLICATION_STATE_EXIT == ::llc::updateFramework(app.Framework));

	::llc::SGUI					& gui			= *framework.GUI;
	::llc::acid					toProcess		= {};
	if(1 == ::llc::guiProcessControls(gui, [&app, &gui](::llc::cid_t id) -> ::llc::err_t {
        if(id == app.IdExit) rtrn 1;
        if(id == app.Open) { gui.Controls.SetHidden(app.Folder.IdControl, false); rtrn ::llc::controlToFront(gui, app.Folder.IdControl); }
        if(id == app.Folder.IdControls[::llc::VIEWPORT_CONTROL_CLOSE]) { gui.Controls.SetHidden(app.Folder.IdControl, true); rtrn 0; }
        if(id == app.Previous || id == app.Next) {
            if(id == app.Previous) app.FolderOffset -= ::llc::min(app.FolderOffset, app.FolderRows.size());
            else if(app.FolderOffset + app.FolderRows.size() < app.FolderEntries.Name.size()) app.FolderOffset += app.FolderRows.size();
            rtrn ::folderRefresh(app);
        }
        if(id == app.Folder.IdDesktopElement) {
            ::llc::string parent;
            if_fail_fe(::llc::pathNameCompose(app.FolderPath, "..", parent));
            rtrn ::folderOpen(app, parent);
        }
        cnst ::llc::err_t button = app.FolderOpen.find(id);
        if(button >= 0) {
            cnst ::llc::u2_t entry = app.FolderOffset + button;
            ::llc::string path;
            if_fail_fe(::llc::pathNameCompose(app.FolderPath, app.FolderEntries.Name[entry], path));
            rtrn app.FolderEntries.Info[entry].Folder ? ::folderOpen(app, path) : ::modelOpen(app, path);
        }
        rtrn 0;
    }))
		return 1;

	if_fail_fe(::llc::viewportUpdate(gui, *framework.RootWindow.Input, app.Folder));
app.Scene->Renderer.Cameras[0].Position.RotateY(app.Framework.FrameInfo.Seconds.LastFrame);
	//timer.Frame();
	//warning_printf("Update time: %f.", (float)timer.LastTimeSeconds);
	return 0;
}

::llc::err_t			draw		(::gme::SApplication & app)							{
	//::llc::STimer															timer;
	::std::lock_guard sceneLock(app.LockGUI);
	::llc::pobj<::llc::rtbgra8d32>	target;
	target->resize(app.Framework.RootWindow.Size, 0x00102030U, 0xFFFFFFFFU);
	for(uint32_t y = 0; y < target->Color.View.metrics().y / 3; ++y)
	for(uint32_t x = 0; x < target->Color.View.metrics().x / 3; ++x) {
		//target->Color.View[y * 3][x * 3]									= uint32_t(::llc::noise1DBase(y * target->Color.View.metrics().x + x + app.Framework.FrameInfo.Microseconds.Total) + app.Framework.FrameInfo.Seconds.Total) | 0xFF000000;
	}

	if_true_e(::llc::failed(::llc::nodeRendererDraw(app.Scene->Renderer, 0, target->Color.View, target->DepthStencil.View)));

	//::llc::array_pod<ubyte_t>												bytesPNG				= 0;
	//::llc::pngFileWrite(target->Color.View, bytesPNG);
	//FILE																	* fp					= 0;
	//fopen_s(&fp, "png_test_generated.png", "wb");
	//if(fp) {
	//	fwrite(bytesPNG.begin(), 1, bytesPNG.size(), fp);
	//	fclose(fp);
	//}

	//::llc::clearTarget(*target);
	{
		
		::llc::guiDraw(*app.Framework.GUI, target->Color.View);
	}
	{
		::std::lock_guard														lock					(app.LockRender);
		app.Offscreen														= target;
	}
	//timer.Frame();
	//warning_printf("Draw time: %f.", (float)timer.LastTimeSeconds);
	app.Framework.RootWindow.Repaint									= true;
	return 0;
}
