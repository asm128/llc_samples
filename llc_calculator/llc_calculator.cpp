#include "llc_app_impl.h"
#include "llc_math_reader.h"
#include "llc_cstring.h"
#include "llc_framework.h"
#include "llc_gui_viewport.h"
#include "llc_runtime.h"
#include "llc_system_key.h"


stxp ::llc::vcst_t CALCULATOR_KEYS[] = {
    "C", "DEL", "(", ")", "sqrt(",
    "7", "8", "9", "/", "^",
    "4", "5", "6", "*", "sin(",
    "1", "2", "3", "-", "cos(",
    "0", ".", "=", "+", "pi"
};

stct SApplication {
    ::llc::SFramework Framework;
    ::llc::SReader<::llc::MATH_READER_TYPE> Reader;
    ::llc::SViewport Viewport = {};
    ::llc::cid_t DisplayExpression = ::llc::CID_INVALID;
    ::llc::cid_t DisplayResult = ::llc::CID_INVALID;
    ::llc::astatic<::llc::cid_t, ::llc::size(CALCULATOR_KEYS)> Buttons = {};
    ::llc::astsc_t<192> Expression = {};
    ::llc::astsc_t<64> Result = {};
    ::llc::u2_t ExpressionLength = 0;
    ::llc::u2_t ResultLength = 1;
    SApplication(::llc::SRuntimeValues & values) : Framework(values, {}) { Result[0] = '0'; }
};

sttc ::llc::err_t calculatorControl(::llc::SGUI & gui, ::llc::cid_t parent, ::llc::rect2s1_t area, ::llc::vcst_t text, ::llc::s1_t theme, ::llc::cid_t & id) {
    id = ::llc::controlCreateChild(gui, parent);
    if_fail_fe(id);
    gui.Controls.Placement[id].Area = area;
    gui.Controls.Placement[id].Border = {2, 2, 2, 2};
    gui.Controls.Placement[id].Margin = {2, 2, 2, 2};
    gui.Controls.Text[id].Text = text;
    gui.Controls.Text[id].Align = ::llc::ALIGN_CENTER;
    gui.Controls.Draw[id].ColorTheme = theme;
    rtrn 0;
}

sttc void calculatorDisplay(SApplication & app) {
    ::llc::SGUI & gui = *app.Framework.GUI;
    // Keep views into the application's fixed buffers. No per-frame formatting or copying.
    cnst ::llc::u2_t visibleChars = ::llc::min(app.ExpressionLength, (::llc::u2_t)48);
    gui.Controls.Text[app.DisplayExpression].Text = visibleChars
        ? ::llc::vcst_t{app.Expression.Storage + app.ExpressionLength - visibleChars, visibleChars}
        : ::llc::vcst_t{"0"};
    gui.Controls.Text[app.DisplayResult].Text = {app.Result.Storage, app.ResultLength};
    gui.Controls.SetUpdated(app.DisplayExpression, false);
    gui.Controls.SetUpdated(app.DisplayResult, false);
}

sttc ::llc::err_t calculatorPress(SApplication & app, ::llc::vcst_t key) {
    if(key == "C") {
        app.ExpressionLength = 0;
        app.ResultLength = 1;
        app.Result[0] = '0';
    }
    else if(key == "DEL") {
        if(app.ExpressionLength)
            --app.ExpressionLength;
    }
    else if(key == "=") {
        double value = 0;
        cnst ::llc::vcst_t source = {app.Expression.Storage, app.ExpressionLength};
        if(!app.ExpressionLength || 0 > ::llc::readerRuleParse(app.Reader, source) || 0 > ::llc::mathExpressionEvaluate(app.Reader, source, value)) {
            cnst ::llc::vcst_t error = "Invalid expression or domain";
            for(::llc::u2_t i = 0; i < error.size(); ++i)
                app.Result[i] = error[i];
            app.ResultLength = error.size();
        }
        else {
            cnst ::llc::err_t length = ::llc::sprintf_s(app.Result.Storage, "%.15g", value);
            if_fail_fe(length);
            app.ResultLength = (::llc::u2_t)length;
        }
    }
    else if(key.size() <= app.Expression.size() - app.ExpressionLength)
        for(::llc::u2_t i = 0; i < key.size(); ++i)
            app.Expression[app.ExpressionLength++] = key[i];
    calculatorDisplay(app);
    rtrn 0;
}

::llc::err_t setup(SApplication & app) {
    if_fail_fe(::llc::mathReaderRulesSet(app.Reader));
    ::llc::SWindow & window = app.Framework.RootWindow;
    window.Size = {570, 465};
    if_null_ve(-1, window.BackBuffer.create());
    if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
    if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));

    ::llc::SGUI & gui = *app.Framework.GUI;
    gui.SelectedFont = 2;
    gui.ColorModeDefault = ::llc::GUI_COLOR_MODE_3D;
    if_fail_fe(::llc::viewportInitialize(gui, app.Viewport));
    cnst ::llc::cid_t root = app.Viewport.IdControl;
    cnst ::llc::cid_t title = root + ::llc::VIEWPORT_CONTROL_TITLE;
    cnst ::llc::cid_t client = root + ::llc::VIEWPORT_CONTROL_TARGET;
    gui.Controls.Placement[root].Area = {{12, 12}, {546, 441}};
    gui.Controls.Placement[root].Border = {3, 3, 3, 3};
    gui.Controls.Placement[root].Margin = {1, 1, 1, 1};
    gui.Controls.Text[title].Text = "Scientific calculator";
    gui.Controls.Text[title].FontSelected = 2;
    gui.Controls.Placement[client].Area.Size = {538, 409};
    gui.Controls.Placement[client].Border = {1, 1, 1, 1};
    app.Viewport.UnfoldedSize = gui.Controls.Placement[root].Area.Size;
    for(::llc::u0_t i = 0; i < ::llc::VIEWPORT_CONTROL_COUNT; ++i)
        gui.Controls.Draw[root + i].ColorTheme = ::llc::ASCII_COLOR_CYAN * 16 + 12;
    if_fail_fe(::calculatorControl(gui, client, {{12, 10}, {510, 32}}, "", ::llc::ASCII_COLOR_LIGHTGREY * 16 + 12, app.DisplayExpression));
    if_fail_fe(::calculatorControl(gui, client, {{12, 48}, {510, 44}}, "", ::llc::ASCII_COLOR_LIGHTGREY * 16 + 12, app.DisplayResult));
    gui.Controls.Text[app.DisplayExpression].Align = ::llc::ALIGN_CENTER_RIGHT;
    gui.Controls.Text[app.DisplayResult].Align = ::llc::ALIGN_CENTER_RIGHT;
    gui.Controls.Text[app.DisplayResult].FontSelected = 2;
    gui.Controls.States[app.DisplayExpression].Mask = ::llc::bit_clear(gui.Controls.States[app.DisplayExpression].Mask, (::llc::GUI_CONTROL_FLAG)(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Focused | ::llc::GUI_CONTROL_FLAG_Selected | ::llc::GUI_CONTROL_FLAG_Action | ::llc::GUI_CONTROL_FLAG_Dragging));
    gui.Controls.States[app.DisplayResult].Mask = ::llc::bit_clear(gui.Controls.States[app.DisplayResult].Mask, (::llc::GUI_CONTROL_FLAG)(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Focused | ::llc::GUI_CONTROL_FLAG_Selected | ::llc::GUI_CONTROL_FLAG_Action | ::llc::GUI_CONTROL_FLAG_Dragging));
    for(::llc::u2_t i = 0; i < ::llc::size(CALCULATOR_KEYS); ++i) {
        cnst ::llc::s1_t col = (::llc::s1_t)(i % 5), row = (::llc::s1_t)(i / 5);
        cnst ::llc::s1_t color = (CALCULATOR_KEYS[i] == "=" ? ::llc::ASCII_COLOR_YELLOW : col >= 3 ? ::llc::ASCII_COLOR_CYAN : ::llc::ASCII_COLOR_LIGHTGREY) * 16 + 12;
        if_fail_fe(::calculatorControl(gui, client, {{(::llc::s1_t)(12 + 102 * col), (::llc::s1_t)(104 + 55 * row)}, {96, 49}}, CALCULATOR_KEYS[i], color, app.Buttons[i]));
    }
    calculatorDisplay(app);
    if_fail_fe(::llc::controlMetricsInvalidate(gui, root));
    rtrn ::llc::guiUpdateMetrics(gui, window.Size, false);
}

::llc::err_t cleanup(SApplication & app) { rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow); }

sttc ::llc::err_t calculatorKeyboard(SApplication & app) {
    cnst ::llc::SInput & input = *app.Framework.RootWindow.Input;
    using namespace ::llc;
    cnst bool shift = input.KeyboardCurrent.KeyState[SYSTEM_KEY_Shift] != 0;
    for(u0_t i = 0; i < 10; ++i) {
        if(input.KeyDown((u0_t)(SYSTEM_KEY_Numpad0 + i)) || (!shift && input.KeyDown((u0_t)('0' + i)))) {
            cnst sc_t digit = (sc_t)('0' + i);
            if_fail_fe(calculatorPress(app, {&digit, 1}));
            rtrn 1;
        }
    }
    cnst stct { u0_t Code; vcst_t Key; } keys[] = {
        {SYSTEM_KEY_Add, "+"}, {SYSTEM_KEY_Subtract, "-"}, {SYSTEM_KEY_Multiply, "*"},
        {SYSTEM_KEY_Divide, "/"}, {SYSTEM_KEY_Decimal, "."}, {SYSTEM_KEY_OEM_minus, "-"},
        {SYSTEM_KEY_OEM_period, "."}, {SYSTEM_KEY_OEM_2, "/"}, {SYSTEM_KEY_Delete, "C"},
        {SYSTEM_KEY_Backspace, "DEL"}, {SYSTEM_KEY_Enter, "="}
    };
    for(cnst auto & key : keys)
        if(input.KeyDown(key.Code)) { if_fail_fe(calculatorPress(app, key.Key)); rtrn 1; }
    if(input.KeyDown(SYSTEM_KEY_OEM_plus)) { if_fail_fe(calculatorPress(app, shift ? "+" : "=")); rtrn 1; }
    if(shift) {
        cnst stct { u0_t Code; vcst_t Key; } shifted[] = {{'9', "("}, {'0', ")"}, {'8', "*"}, {'6', "^"}};
        for(cnst auto & key : shifted)
            if(input.KeyDown(key.Code)) { if_fail_fe(calculatorPress(app, key.Key)); rtrn 1; }
    }
    rtrn 0;
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
    if(systemRequestedExit) rtrn ::llc::APPLICATION_STATE_EXIT;
    cnst ::llc::err_t frameworkResult = ::llc::updateFramework(app.Framework);
    if(frameworkResult) rtrn frameworkResult;
    ::llc::SWindow & window = app.Framework.RootWindow;
    ::llc::SGUI & gui = *app.Framework.GUI;
    if(window.Closed || window.Input->KeyDown(::llc::SYSTEM_KEY_Escape) || gui.Controls.IsAction(app.Viewport.IdControl + ::llc::VIEWPORT_CONTROL_CLOSE))
        rtrn ::llc::APPLICATION_STATE_EXIT;
    cnst ::llc::err_t keyboard = calculatorKeyboard(app);
    if_fail_fe(keyboard);
    if(!keyboard)
        for(::llc::u2_t i = 0; i < app.Buttons.size(); ++i)
            if(gui.Controls.IsAction(app.Buttons[i]))
                if_fail_fe(calculatorPress(app, CALCULATOR_KEYS[i]));
    if_fail_fe(::llc::viewportUpdate(gui, *window.Input, app.Viewport));
    if_fail_fe(::llc::guiUpdateMetrics(gui, window.Size, false));
    ::llc::sleep(1);
    rtrn 0;
}

::llc::err_t draw(SApplication & app) {
    ::llc::SWindow & window = app.Framework.RootWindow;
    if(window.NoDraw) rtrn 0;
    if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
    if_fail_fe(window.BackBuffer->Color.View.fill(::llc::SColorBGRA{16, 14, 12}));
    rtrn ::llc::guiDraw(*app.Framework.GUI, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLC calculator")
