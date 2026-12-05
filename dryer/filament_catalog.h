#include "llc_json.h"

#ifndef CATALOG_H_8372492
#define CATALOG_H_8372492

namespace dry
{
	LLC_USING_TYPEINT();
	LLC_USING_VIEW();
	LLC_USING_APOD();
	LLC_USING_STRING();
#pragma pack(push, 1)
	struct SSpool {
		s3_t								UniqueId				= 0;
		s3_t								TimestampLoaded			= 0;
		s3_t								TimestampUnloaded		= 0;
		s3_t								TimestampDryed			= 0;

		s1_t								Brand					= -1;
		s1_t								Material				= -1;
		s1_t								Color					= -1;
		s1_t								Notes					= -1;
		s1_t								Density					= -1;
		s1_t								Diameter				= -1;
		s1_t								SpoolSize				= -1;
		s1_t								MaxDryingTemperature	= -1;
	};
#pragma pack(pop)

	struct SSpoolData {
		s3_t								UniqueId				= 0;
		::llc::vcst_t						Brand					= {};
		::llc::vcst_t						Material				= {};
		::llc::vcst_t						Color					= {};
		::llc::vcst_t						Notes					= {};
		double								Density					= {};
		double								Diameter				= {};
		s2_t								SpoolSize				= {};
		s0_t 								MaxDryingTemperature	= {};
	};

	struct SSpoolCatalog {
		::llc::aobj<::llc::vcst_t>		 Brand					;
		::llc::aobj<::llc::vcst_t>		 Material				;
		::llc::aobj<::llc::vcst_t>		 Color					;
		::llc::aobj<::llc::vcst_t>		 Notes					;
		::llc::aobj<::llc::f3_t>			Density					;
		::llc::aobj<::llc::f3_t>			Diameter				;
		::llc::aobj<::llc::s2_t>			SpoolSize				;
		::llc::aobj<::llc::s0_t>			MaxDryingTemperature	;

		::llc::array_pod<::dry::SSpool>		FilamentLoaded			;
		::llc::array_pod<::dry::SSpool>		FilamentHistory			;

		::llc::SJSONFile					JSONData				;

		b8_t								Exists					(s3_t uniqueId) {
			for(u2_t  iId = 0; iId < FilamentLoaded.size(); ++iId) {
				if(FilamentLoaded[iId].UniqueId == uniqueId)
					return true;
			}
			return false;
		}
	};

	::llc::err_t						catalogSave		(::dry::SSpoolCatalog & catalog, ::llc::vcst_t filename);
	::llc::err_t						catalogLoad		(::dry::SSpoolCatalog & catalog, ::llc::vcst_t filename);
	::llc::err_t						catalogRemove	(::dry::SSpoolCatalog & catalog, ::llc::s2_t index);
	::llc::err_t						catalogAdd
		( ::dry::SSpoolCatalog	& catalog
		, cnst SSpoolData		& spoolToAdd
		, s3_t				timeLoaded
		, s3_t				timeUnloaded
		, s3_t				timeDryed
		, b8_t					history
		);
}

#endif //CATALOG_H_8372492
