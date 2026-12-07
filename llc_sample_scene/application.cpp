#include "application.h"
#include "llc_png.h"
#include "llc_grid_copy.h"
#include "llc_grid_scale.h"
#include "llc_encoding.h"
#include "llc_json_expression.h"
#include "llc_file.h"
#include "llc_noise.h"

//#define LLC_AVOID_LOCAL_APPLICATION_MODULE_MODEL_EXECUTABLE_RUNTIME
#include "llc_app_impl.h"

LLC_DEFINE_APPLICATION_ENTRY_POINT(::gme::SApplication, "Pablo - Tinkercad house (STL scene)");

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
		::llc::controlSetParent(gui.Controls, app.IdExit, -1);
	}

	// Set up main camera
	app.Scene.Renderer.Cameras.push_back(::llc::vcst_t("0"), {});
	app.Scene.Renderer.Cameras[0].Angle									= ::llc::math_pi * .25;
	app.Scene.Renderer.Cameras[0].ClipPlanes							= {.01f, 1000.0f};
	app.Scene.Renderer.Cameras[0].Position								= {200, 75, 200};
	app.Scene.Renderer.Cameras[0].Target								= {-15, 0, 0};
	app.Scene.Renderer.Cameras[0].Up									= {0, 1, 0};

	app.Scene.Renderer.Lights.push_back(::llc::vcst_t("0"), {});
	app.Scene.Renderer.Lights[0].Ambient								= ::llc::DARKGRAY;
	app.Scene.Renderer.Lights[0].Diffuse								= ::llc::GRAY;
	app.Scene.Renderer.Lights[0].Specular								= ::llc::WHITE;
	app.Scene.Renderer.Lights[0].Position								= {};
	app.Scene.Renderer.Lights[0].Direction								= {.5, .5, -.5};
	app.Scene.Renderer.Lights[0].Direction.Normalize();
	app.Scene.Renderer.Lights[0].Angle									= ::llc::math_pi * .25;
	app.Scene.Renderer.Lights[0].RangeSquared							= 10000;
	app.Scene.Renderer.Lights[0].Type									= ::llc::GLIGHT_TYPE_DIRECTIONAL;
	app.Scene.Renderer.Lights[0].Disabled								= false;

	do { if_fail_fef(app.IdModel = (::llc::cid_t)app.Scene.CreateFromFile("../llc_samples/llc_sample_scene/assets/icon_home.stl"), "%s", ""); } while(0);
	memset
		( (void*)app.Scene.Renderer.VertexColors[app.Scene.Renderer.Nodes[app.IdModel].VertexColor].begin()
		, 0xC0
		, app.Scene.Renderer.VertexColors[app.Scene.Renderer.Nodes[app.IdModel].VertexColor].size() * sizeof(::llc::u2_t)
		);
	return 0;
}

::llc::err_t			update			(::gme::SApplication & app, bool exitSignal)	{
	//::llc::STimer				timer;
	if_true_vi(::llc::APPLICATION_STATE_EXIT, exitSignal);
	{
		::std::lock_guard			lock			(app.LockRender);
		app.Framework.RootWindow.BackBuffer	= app.Offscreen;
	}
	::llc::SFramework			& framework		= app.Framework;
	if_true_vi(::llc::APPLICATION_STATE_EXIT, ::llc::APPLICATION_STATE_EXIT == ::llc::updateFramework(app.Framework));

	::llc::SGUI					& gui			= *framework.GUI;
	::llc::acid					toProcess		= {};
	if(1 == ::llc::controlHandle(gui.Controls, [&app](::llc::cid_t iControl) { return one_if(iControl == app.IdExit); }))
		return 1;

	app.Scene.Renderer.Cameras[0].Position.RotateY(app.Framework.FrameInfo.Seconds.LastFrame);
	//timer.Frame();
	//warning_printf("Update time: %f.", (float)timer.LastTimeSeconds);
	return 0;
}

::llc::err_t			draw		(::gme::SApplication & app)							{
	//::llc::STimer															timer;
	::llc::pobj<::llc::rtbgra8d32>	target;
	target->resize(app.Framework.RootWindow.Size, 0x00102030U, 0xFFFFFFFFU);
	for(::llc::u2_t y = 0; y < target->Color.View.metrics().y / 3; ++y)
	for(::llc::u2_t x = 0; x < target->Color.View.metrics().x / 3; ++x) {
		//target->Color.View[y * 3][x * 3]									= ::llc::u2_t(::llc::noise1DBase(y * target->Color.View.metrics().x + x + app.Framework.FrameInfo.Microseconds.Total) + app.Framework.FrameInfo.Seconds.Total) | 0xFF000000;
	}

	if_true_e(::llc::failed(::llc::nodeRendererDraw(app.Scene.Renderer, 0, target->Color.View, target->DepthStencil.View)));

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
		::std::lock_guard														lock					(app.LockGUI);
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
