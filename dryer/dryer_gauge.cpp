#include "dryer_gauge.h"
#include "llc_raster_lh.h"
#include "llc_bitmap_target.h"
#include "llc_sphere.h"

usns llc;

::llc::err_t	dry::gaugeBuildRadial		(::dry::SGaugeFeeder & gauge, cnst ::llc::circlef2_t & gaugeMetrics, s1_t resolution, s1_t width) {
	cnst double				stepUnit		= (1.0 / resolution) * ::llc::math_2pi;
	cnst ::llc::spheref2_t	sphereMetrics	= {gaugeMetrics.Radius, {gaugeMetrics.Center.x, gaugeMetrics.Center.y, .5f}};
	cnst double				outerRadius		= gaugeMetrics.Radius;
	cnst double				innerRadius		= outerRadius - width;
	for(s1_t iStep = 0, stepCount = resolution; iStep < stepCount; ++iStep) {
		cnst ::llc::SSinCos	sinCos			= {llc::sin(iStep * stepUnit), -llc::cos(iStep * stepUnit)};
		cnst ::llc::n3f3_t	relativePosSmall	=
			{ sinCos.Sin * innerRadius
			, sinCos.Cos * innerRadius
			};
		cnst ::llc::n3f3_t	relativePos		=
			{ sinCos.Sin * outerRadius
			, sinCos.Cos * outerRadius
			};
		gauge.Vertices.push_back(sphereMetrics.Center + relativePosSmall.f2());
		gauge.Vertices.push_back(sphereMetrics.Center + relativePos.f2());
	}
	for(s1_t iStep = 0, stepCount = (s1_t)(resolution * 2) - 3; iStep < stepCount; ++iStep) {
		gauge.Indices.push_back({s1_t(0 + iStep), s1_t(1 + iStep), s1_t(2 + iStep)});
		gauge.Indices.push_back({s1_t(1 + iStep), s1_t(3 + iStep), s1_t(2 + iStep)});
	}
	cnst s1_t	iStep	= s1_t(gauge.Vertices.size() - 2);
	gauge.Indices.push_back({s1_t(0 + iStep), s1_t(1 + iStep), 0});
	gauge.Indices.push_back({s1_t(1 + iStep), 1, 0});
	gauge.MaxValue = resolution;
	return 0;
}

::llc::err_t	dry::gaugeImageUpdate
	( ::dry::SGaugeFeeder & gauge
	, ::llc::grid<::llc::bgra> target
	, ::llc::rgbaf colorMin
	, ::llc::rgbaf colorMid
	, ::llc::rgbaf colorMax
	, ::llc::bgra colorEmpty
	, b8_t radialColor
	) {
	sttc ::llc::imgu2_t	dummyDepth;
	cnst ::llc::n3f2_t	center3					= (gauge.Vertices[1] - gauge.Vertices[gauge.Vertices.size() / 2 + 1]) / 2 + gauge.Vertices[gauge.Vertices.size() / 2 + 1];
	cnst ::llc::n2f2_t	center2					= {center3.x, center3.y};
	cnst double			radiusLarge				= (center3 - gauge.Vertices[1]).Length();
	cnst double			radiusSmall				= (center3 - gauge.Vertices[0]).Length();
	cnst double			radiusHalfWidth			= (radiusLarge - radiusSmall) / 2;
	cnst double			radiusCenter				= radiusHalfWidth + radiusSmall;
	dummyDepth.resize(target.metrics(), 0xFFFFFFFFU);
	::llc::apod<::llc::n2s1_t>	pixelCoords;
	::llc::apod<::llc::trif2_t>	triangleWeights;
	for(u2_t  iTriangle = 0, triangleCount = gauge.Indices.size(); iTriangle < triangleCount; ++iTriangle) {
		cnst ::llc::tri3f2_t	triangleCoords			= {
			  gauge.Vertices[gauge.Indices[iTriangle].A]
			, gauge.Vertices[gauge.Indices[iTriangle].B]
			, gauge.Vertices[gauge.Indices[iTriangle].C]
			};
		cnst double			colorFactor				= radialColor ? ::llc::min(1.0, iTriangle / (double)triangleCount) : gauge.CurrentValue / (float)gauge.MaxValue;
		::llc::rgbaf			finalColor;
		b8_c				isEmptyGauge				= ((iTriangle + 2) >> 1) >= (u2_t )gauge.CurrentValue * 2;
		finalColor = isEmptyGauge
			? ::llc::rgbaf(colorEmpty)
			: (colorFactor < .5)
				? ::llc::interpolate_linear(colorMin, colorMid, ::llc::min(1.0, iTriangle * 2.25 / (double)triangleCount))
				: ::llc::interpolate_linear(colorMid, colorMax, (colorFactor - .5) * 2)
			;
		finalColor.Clamp();
		pixelCoords.clear();
		::llc::drawTriangle(target.metrics(), triangleCoords, pixelCoords, triangleWeights, dummyDepth);
		for(u2_t  iPixelCoord = 0; iPixelCoord < pixelCoords.size(); ++iPixelCoord) {
			cnst ::llc::n2s1_t	pixelCoord					= pixelCoords[iPixelCoord];
//#define GAUGE_NO_SHADING
#ifndef GAUGE_NO_SHADING
			cnst ::llc::n2f2_t	floatCoord					= pixelCoord.f2();
			cnst double			distanceFromCenter			= (floatCoord - center2).Length();
			cnst double			distanceFromRadiusCenter	= llc::fabs(distanceFromCenter - radiusCenter) / radiusHalfWidth;
			finalColor.a = (float)(1.f - distanceFromRadiusCenter);
#else
			(void)radiusCenter;
#endif
			::llc::bgra & targetPixel = target[pixelCoord.y][pixelCoord.x];
			targetPixel = ::llc::interpolate_linear(::llc::rgbaf{targetPixel}, finalColor, finalColor.a);
			targetPixel.a = u0_t (finalColor.a * 255);
		}
	}
	return 0;
}
