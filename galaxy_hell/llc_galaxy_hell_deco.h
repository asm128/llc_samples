#include "llc_particle.h"
#include "llc_array_static.h"
#include "llc_font.h"
#include "llc_apod_range.h"
#include "llc_apod_n2.h"

#ifndef LLC_GALAXY_HELL_DECO_H_293874239874
#define LLC_GALAXY_HELL_DECO_H_293874239874

namespace ghg 
{
	struct SStars	{
		::llc::an2f2_t		Position			= {};
		::llc::af2_t		Speed				= {};
		::llc::af2_t		Brightness			= {};

		int					Reset				(::llc::n2u1_t targetSize, ::llc::u1_t starCount = 128)	{
			if(0 == targetSize.y || 0 == targetSize.x) 
				return 0;
			Speed		.resize(starCount);
			Brightness	.resize(starCount);
			Position	.resize(starCount);
			for(::llc::u2_t iStar = 0; iStar < Brightness.size(); ++iStar) {
				Speed		[iStar]		= float(16 + (rand() % 64));
				Brightness	[iStar]		= float(1.0 / RAND_MAX * rand());
				Position	[iStar].y	= float(rand() % targetSize.y);
				Position	[iStar].x	= float(rand() % targetSize.x);
			}
			return 0;
		}

		int					Update				(::llc::n2u1_t targetSize, float secondsLastFrame)	{
			stxp	double			randUnit			= 1.0 / RAND_MAX;
			for(::llc::u2_t iStar = 0; iStar < Brightness.size(); ++iStar) {
				::llc::n2f2_t			& starPos			= Position[iStar];
				float					& starSpeed			= Speed[iStar];
				starPos.y			+= starSpeed * secondsLastFrame;
				Brightness[iStar]	= float(randUnit * rand());
				if(starPos.y >= targetSize.y) {
					starSpeed			= float(16 + (rand() % 64)) * .1f;
					starPos.y			= 0;
				}
				if(starPos.x >= targetSize.x) {
					starSpeed			= float(16 + (rand() % 64)) * .1f;
					starPos.y			= 0;
				}
			}
			return 0;
		}
	};

	struct SDebris	{
		::llc::af2_t		Brightness			= {};
		::llc::SParticles3	Particles			= {};
		
		int					Remove				(int32_t iParticle)	{
			Brightness.remove_unordered(iParticle);
			return Particles.Remove(iParticle);
		}

		int					Create				(const ::llc::n3f2_t & position, const ::llc::n3f2_t & direction, float speed, float brightness)	{
			Particles.Create(position, direction, speed);
			return Brightness.push_back(brightness);
		}

		int					SpawnSpherical		(::llc::u2_t countDebris, const ::llc::n3f2_t & position, float speedDebris, float brightness)	{
			stxp	double			randUnit			= ::llc::math_2pi / RAND_MAX;
			for(::llc::u2_t iDebris = 0; iDebris < countDebris; ++iDebris) {
				::llc::n3f2_t									direction			= {0, 1, 0};
				direction.RotateX(rand() * randUnit);
				direction.RotateY(rand() * randUnit);
				direction.Normalize();
				Create(position, direction, speedDebris, brightness);
			}
			return 0;
		}

		int					SpawnDirected		(::llc::u2_t countDebris, double noiseFactor, const ::llc::n3f2_t & direction, const ::llc::n3f2_t & position, float speedDebris, float brightness)	{
			stxp	double			randUnit			= ::llc::math_2pi / RAND_MAX;
			for(::llc::u2_t iDebris = 0; iDebris < countDebris; ++iDebris) {
				::llc::n3f2_t									finalDirection		= {0, 1, 0};
				finalDirection.RotateX(rand() * randUnit);
				finalDirection.RotateY(rand() * randUnit);
				finalDirection.Normalize();
				Create(position, ::llc::interpolate_linear(direction, finalDirection, noiseFactor), speedDebris, brightness);
			}
			return 0;
		}

		int					Update				(float secondsLastFrame)	{
			Particles.IntegrateSpeed(secondsLastFrame);
			for(::llc::u2_t iShot = 0; iShot < Particles.Position.size(); ++iShot) {
				float					& speed				= Particles.Speed		[iShot];
				float					& brightness 		= Brightness			[iShot];
				brightness			-= secondsLastFrame;
				if(0 > brightness)
					Remove(iShot);
				else 
					speed				-= secondsLastFrame * ((0 > speed) ? (rand() % 16) * 5 : (rand() % 16));
			}
			return 0;
		}
	};


#pragma pack(push, 1)
	struct STriColor {
		::llc::u2_t			Min;
		::llc::u2_t			Mid;
		::llc::u2_t			Max;
	};
	struct SScoreParticle {
		int32_t				Score;
		float				Brightness;
		::llc::u0_t				IndexColor;
	};
#pragma pack(pop)

	struct SScoreParticles {
		::llc::apod<::ghg::SScoreParticle>			Scores		= {};
		::llc::SParticles3							Particles	= {};
		::llc::array_static<::ghg::STriColor, 256>	Palette		= {{0xFF00FF00, 0xFFFFEE11, 0xFFFF0000}, };

		int								Remove				(int32_t iParticle)	{
			Scores.remove_unordered(iParticle);
			return Particles.Remove(iParticle);
		}

		int								Create				(const ::llc::n3f2_t & position, const ::llc::n3f2_t & direction, float speed, const ::ghg::SScoreParticle & score)	{
			Particles.Create(position, direction + (direction * (score.Score * .0001)), speed);
			return Scores.push_back(score);
		}

		int								Update				(float secondsLastFrame)	{
			Particles.IntegrateSpeed(secondsLastFrame);
			for(::llc::u2_t iShot = 0; iShot < Particles.Position.size(); ++iShot) {
				::ghg::SScoreParticle		& particle			= Scores[iShot];
				float						& brightness 		= particle.Brightness;
				brightness				-= secondsLastFrame;
				if(0 >= brightness)
					Remove(iShot);
				else {
					float						& speed				= Particles.Speed[iShot];
					if(speed > 0)
						speed					-= secondsLastFrame;// * ((0 > speed) ? (rand() % 16) * 5 : (rand() % 16));
					else
						Remove(iShot);
				}
			}
			return 0;
		}
	};

	struct SExplosion {
		int32_t							IndexMesh;
		int32_t							IndexImage;
		::llc::arangeu1_t				Slices;
		::llc::SParticles3				Particles;

		int								Remove				(::llc::u2_t iSlice)			{
			Particles.Remove(iSlice);
			return Slices.remove_unordered(iSlice);
		}
		int								Update				(float secondsLastFrame)	{
			Particles.IntegrateSpeed(secondsLastFrame);
			for(::llc::u2_t iSlice = 0; iSlice < Particles.Speed.size(); ++iSlice) {
				float								& speed				= Particles.Speed[iSlice];
				//speed							-= secondsLastFrame * (rand() % 16);
				speed							-= secondsLastFrame * ((0 > speed) ? (rand() % 16) * 5 : (rand() % 16));
				if (speed < -30)
					Remove(iSlice--);
			}
			return 0;
		}
	};

		// Deco elements don't affect any relevant game variables. ie. they only use the game state as constants
	struct SDecoState {
		::ghg::SStars					Stars							= {};
		::ghg::SDebris					Debris							= {};
		::ghg::SScoreParticles			ScoreParticles					= {};
		::llc::aobj<::ghg::SExplosion>	Explosions						= {};

		double							AnimationTime					= 0;

		::llc::SRasterFontManager		FontManager						= {};
	};

	::llc::err_t					decoExplosionAdd	(::llc::aobj<::ghg::SExplosion> & explosions, int32_t indexMesh, int32_t indexImage, ::llc::u2_t triangleCount, const ::llc::n3f2_t &collisionPoint, double debrisSpeed);
	::llc::err_t					decoUpdate			(::ghg::SDecoState & decoState, double secondsLastFrame, double relativeSpeed, const ::llc::n2u1_t & screenMetrics);
}

#endif // LLC_GALAXY_HELL_DECO_H_293874239874
