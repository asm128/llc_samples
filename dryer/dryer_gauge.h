#include "llc_img_color.h"
#include "llc_circle.h"
#include "llc_tri.h"
#include "llc_n3.h"

#ifndef DRYER_GAUGE_H_92863423
#define DRYER_GAUGE_H_92863423

namespace dry
{
	usns llc;
	struct SGaugeFeeder {
		::llc::apod<::llc::n3f2_t>							Vertices				= {};
		::llc::apod<::llc::tris1_t>							Indices					= {};
		s1_t												CurrentValue			= 0;
		s1_t												MaxValue				= 64;
		::llc::img<::llc::bgra>								Image					= {};

		stxp	::llc::rgbaf								COLOR_MIN_DEFAULT		= ::llc::GREEN;
		stxp	::llc::rgbaf								COLOR_MID_DEFAULT		= ::llc::ORANGE;
		stxp	::llc::rgbaf								COLOR_MAX_DEFAULT		= ::llc::RED;
		stxp	::llc::rgbaf								COLOR_BKG_DEFAULT		= ::llc::BROWN * .5 + ::llc::DARKBLUE * .5;

		inln	s1_t										SetValue				(float weight)							nxpt	{ return CurrentValue = s1_t(weight * MaxValue); }
				s1_t										SetValue				(float currentValue, u2_t  maxValue)	nxpt	{ return SetValue(currentValue / maxValue); }
	};


	enum GAUGE : u0_t
		{ GAUGE_TEMPERATURE	= 0
		, GAUGE_VACUUM
		, GAUGE_HUMIDITY
		, GAUGE_COUNT
		};
	struct SGaugeDryer {
		::dry::SGaugeFeeder		Gauges[GAUGE_COUNT]		= {};
		::llc::img8bgra			Image					= {};
	};

	::llc::err_t			gaugeBuildRadial		(::dry::SGaugeFeeder & gauge, cnst ::llc::circlef2_t & gaugeMetrics, s1_t resolution, s1_t width);
	::llc::err_t										gaugeImageUpdate		(::dry::SGaugeFeeder & gauge, ::llc::grid<::llc::bgra> target, ::llc::rgbaf colorMin = ::dry::SGaugeFeeder::COLOR_MIN_DEFAULT, ::llc::rgbaf colorMid = ::dry::SGaugeFeeder::COLOR_MID_DEFAULT, ::llc::rgbaf colorMax = ::dry::SGaugeFeeder::COLOR_MAX_DEFAULT, ::llc::bgra colorEmpty = ::dry::SGaugeFeeder::COLOR_BKG_DEFAULT, b8_t radialColor = true);
	inln	::llc::err_t								gaugeImageUpdate		(::dry::SGaugeFeeder & gauge, ::llc::rgbaf colorMin = ::dry::SGaugeFeeder::COLOR_MIN_DEFAULT, ::llc::rgbaf colorMid = ::dry::SGaugeFeeder::COLOR_MID_DEFAULT, ::llc::rgbaf colorMax = ::dry::SGaugeFeeder::COLOR_MAX_DEFAULT, ::llc::bgra colorEmpty = ::dry::SGaugeFeeder::COLOR_BKG_DEFAULT, b8_t radialColor = true) {
		gauge.Image.Texels.fill({0, 0, 0, 0});
		return ::dry::gaugeImageUpdate(gauge, gauge.Image, colorMin, colorMid, colorMax, colorEmpty, radialColor);
	}
}

#endif // DRYER_GAUGE_H_92863423
