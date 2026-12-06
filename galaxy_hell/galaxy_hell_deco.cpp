#include "llc_galaxy_hell_deco.h"
#include "llc_noise.h"

static constexpr int		MAX_SLICE_TRIANGLES		= 32;

int							ghg::decoExplosionAdd	(::llc::aobj<::ghg::SExplosion> & explosions, int32_t indexMesh, int32_t indexImage, ::llc::u2_t triangleCount, const ::llc::n3f2_t &collisionPoint, double debrisSpeed) {
	::ghg::SExplosion				newExplosion			= {};
	newExplosion.IndexMesh		= indexMesh;
	newExplosion.IndexImage		= indexImage;
	for(::llc::u2_t iTriangle = 0; iTriangle < triangleCount; ) {
		const	::llc::u2_t				sliceTriangleCount		= ::llc::min((::llc::u2_t)(::llc::noise1DBase(explosions.size() * triangleCount + iTriangle + 1) % MAX_SLICE_TRIANGLES), (::llc::u2_t)(triangleCount - iTriangle));
		newExplosion.Slices.push_back({(::llc::u1_t)iTriangle, (::llc::u1_t)sliceTriangleCount});
		iTriangle					+= sliceTriangleCount;

		::llc::n3f2_t			direction				= {0, 1, 0};
		direction.RotateX(rand() * (::llc::math_2pi / RAND_MAX));
		direction.RotateY(rand() * (::llc::math_2pi / RAND_MAX));
		direction.RotateZ(rand() * (::llc::math_2pi / RAND_MAX));
		direction.Normalize();
		newExplosion.Particles.Create(collisionPoint, direction, (float)debrisSpeed);
	}
	for(::llc::u2_t iExplosion = 0; iExplosion < explosions.size(); ++iExplosion) {
		::ghg::SExplosion				& explosion				= explosions[iExplosion];
		if(0 == explosion.Slices.size()) {
			explosion					= newExplosion;
			return iExplosion;
		}
	}
	return explosions.push_back(newExplosion);
}

::llc::err_t				ghg::decoUpdate			(::ghg::SDecoState & decoState, double secondsLastFrame, double relativeSpeed, const ::llc::n2<::llc::u1_t> & screenMetrics)		{
	// Update background stars
	decoState.Stars			.Update(screenMetrics, (float)secondsLastFrame);
	decoState.ScoreParticles.Update((float)secondsLastFrame);
	decoState.Debris		.Update((float)secondsLastFrame);

	// Create and update random debris traveling in the wind
	const int32_t											randDebris			= rand();
	decoState.Debris.Create({200.0f, ((randDebris % 2) ? -1.0f : 1.0f) * (randDebris % 400), ((randDebris % 3) ? -1.0f : 1.0f) * (randDebris % 400)}, {-1, 0, 0}, 400, 2);
	for(::llc::u2_t iParticle = 0; iParticle < decoState.Debris.Particles.Position.size(); ++iParticle)
		decoState.Debris.Particles.Position[iParticle].x	-= (float)(relativeSpeed * secondsLastFrame);

	// Update explosions 
	for(::llc::u2_t iExplosion = 0; iExplosion < decoState.Explosions.size(); ++iExplosion) {
		::ghg::SExplosion			& explosion			= decoState.Explosions[iExplosion];
		explosion.Update((float)secondsLastFrame);
		for(::llc::u2_t iParticle = 0; iParticle < explosion.Particles.Position.size(); ++iParticle)
			explosion.Particles.Position[iParticle].x	-= (float)(relativeSpeed * secondsLastFrame);
	}

	return 0;
}
