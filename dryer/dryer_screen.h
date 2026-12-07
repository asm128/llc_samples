#include "llc_gui.h"
#include "llc_png.h"

#ifndef DRYER_SCREEN_H_239087923
#define DRYER_SCREEN_H_239087923

namespace dry
{
#pragma pack(push, 1)
	struct SControlParams {
		::llc::GUI_COLOR_MODE	ColorMode		;
		::llc::cid_t			Id				;
		::llc::cid_t			IdParent		;
		b8_t					Design			;
		b8_t					NoBackground	;
		b8_t					NoHoverEffect	;
		b8_t					FrameOut		;
		::llc::ALIGN			Align			;
		::llc::rect2s1_t		Area			;
		::llc::rectu1_t			Border			;
		::llc::rectu1_t			Margin			;
		::llc::vcst_t			Text			;
		::llc::ALIGN			TextAlign		;
		::llc::ALIGN			IconAlign		;
		::llc::vcst_t			IconPathOff		;
		::llc::vcst_t			IconPathOn		;
		::llc::n2<bool>			AdjustToText	;
	};
#pragma pack(pop)

	struct SControlImages {
		::llc::img8bgra		On	;
		::llc::img8bgra		Off	;
	};

	template<size_t _countControls>
	struct SScreen {
		::llc::astatic<::llc::cid_t, _countControls>				ControlIds;
		::llc::astatic<::dry::SControlImages, _countControls>		ControlIcons;

		inln														SScreen			()	{ ::llc::view<::llc::cid_t>{ControlIds}.fill(-1); }
	};

	template<typename _tScreen, size_t _countControls>
	sttc llc::err_t						setupScreenFromControlParams	(::llc::SGUI & gui, ::llc::cid_t rootControlIndex, _tScreen & screen, cnst ::dry::SControlParams (&controlSetupList)[_countControls])	{
		::llc::SPNGData									pngCache				= {};
		for(u2_t  iControl = 0; iControl < _countControls; ++iControl) {
			cnst SControlParams							& controlSetup			= controlSetupList[iControl];
			cnst ::llc::cid_t									controlIndex
				= screen.ControlIds[controlSetup.Id]	= ::llc::controlCreate(gui);

			::llc::SControlPlacement						& control				= gui.Controls.Placement	[controlIndex];
			::llc::SControlText								& controlText			= gui.Controls.Text			[controlIndex];
			::llc::SControlDraw								& controlDraw			= gui.Controls.Draw			[controlIndex];
			::llc::SControlImage							& controlImage			= gui.Controls.Images		[controlIndex];
			::llc::SControlState							& controlState			= gui.Controls.States		[controlIndex];
			::llc::SControlConstraints						& controlConstraints	= gui.Controls.Constraints	[controlIndex];
			control.Align								= controlSetup.Align		;
			control.Area								= controlSetup.Area			;
			control.Border								= controlSetup.Border		;
			control.Margin								= controlSetup.Margin		;
			controlImage.ImageAlign						= controlSetup.IconAlign	;
			controlText.Text							= controlSetup.Text			;
			controlText.Align							= controlSetup.TextAlign	;
			controlConstraints.AttachSizeToText			= controlSetup.AdjustToText	;
			controlDraw.NoBorder							= controlSetup.Design		;
			controlDraw.ColorMode						= controlSetup.ColorMode	;
			controlDraw.NoClient							= controlSetup.NoBackground;
			controlDraw.FrameOut							= controlSetup.FrameOut;
			if(controlSetup.NoHoverEffect)
				controlState.Mask							= ::llc::bit_clear(controlState.Mask, ::llc::GUI_CONTROL_FLAG_Hovered);
			::llc::controlSetParent(gui.Controls, controlIndex, (controlSetup.IdParent == -1) ? rootControlIndex : screen.ControlIds[controlSetup.IdParent]);

			if((controlSetup.IconPathOff == controlSetup.IconPathOn) && controlSetup.IconPathOn.size()) {
				if_fail_cef(::llc::pngFileLoad(pngCache, controlSetup.IconPathOff, screen.ControlIcons[controlSetup.Id].Off), "Failed to load icon: '%.*s'", controlSetup.IconPathOff.begin());
				gui.Controls.Views[controlIndex]				= screen.ControlIcons[controlSetup.Id].Off.View;
				screen.ControlIcons[controlSetup.Id].On.View	= screen.ControlIcons[controlSetup.Id].Off.View;
			}
			else {
				if(controlSetup.IconPathOn.size()) {
					if_fail_cef(::llc::pngFileLoad(pngCache, controlSetup.IconPathOn , screen.ControlIcons[controlSetup.Id].On), "Failed to load icon: '%.*s'", controlSetup.IconPathOn.begin());
					gui.Controls.Views[controlIndex]				= screen.ControlIcons[controlSetup.Id].On.View;
				}
				if(controlSetup.IconPathOff.size()) {
					if_fail_cef(::llc::pngFileLoad(pngCache, controlSetup.IconPathOff, screen.ControlIcons[controlSetup.Id].Off), "Failed to load icon: '%.*s'", controlSetup.IconPathOff.begin());
					gui.Controls.Views[controlIndex]				= screen.ControlIcons[controlSetup.Id].Off.View;
				}
			}
		}
		return 0;
	}

} // namespace

#endif // DRYER_SCREEN_H_239087923
