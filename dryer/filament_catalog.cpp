#include "filament_catalog.h"

#include "llc_json.h"
#include "llc_file.h"
#include "llc_path.h"
#include "llc_label.h"
#include "llc_string.h"

#include "llc_string_compose.h"

#include <ctime>

usns llc;

llc::err_t dry::catalogAdd
		( ::dry::SSpoolCatalog		& catalog
		, cnst ::dry::SSpoolData	& spoolData
		, s3_t					timeLoaded
		, s3_t					timeUnloaded
		, s3_t					timeDryed
		, b8_t						history
		) {
	::dry::SSpool							newFilament			= {};
	newFilament.UniqueId				= spoolData.UniqueId;
	newFilament.Brand					= (s1_t)::llc::find(spoolData.Brand					, ::llc::view<::llc::vcst_c>{catalog.Brand		});
	newFilament.Material				= (s1_t)::llc::find(spoolData.Material				, ::llc::view<::llc::vcst_c>{catalog.Material	});
	newFilament.Color					= (s1_t)::llc::find(spoolData.Color					, ::llc::view<::llc::vcst_c>{catalog.Color		});
	newFilament.Notes					= (s1_t)::llc::find(spoolData.Notes					, ::llc::view<::llc::vcst_c>{catalog.Notes		});
	newFilament.Density					= (s1_t)::llc::find(spoolData.Density				, ::llc::view<::llc::f3_c>{catalog.Density	});
	newFilament.Diameter				= (s1_t)::llc::find(spoolData.Diameter				, ::llc::view<::llc::f3_c>{catalog.Diameter	});
	newFilament.SpoolSize				= (s1_t)::llc::find(spoolData.SpoolSize				, ::llc::view<::llc::s2_c>{catalog.SpoolSize	});
	newFilament.MaxDryingTemperature	= (s1_t)::llc::find(spoolData.MaxDryingTemperature	, ::llc::view<::llc::s0_c>{catalog.MaxDryingTemperature	});
	if(-1 == newFilament.Brand					) newFilament.Brand					= (s1_t)catalog.Brand				.push_back(::llc::label(spoolData.Brand		));
	if(-1 == newFilament.Material				) newFilament.Material				= (s1_t)catalog.Material				.push_back(::llc::label(spoolData.Material	));
	if(-1 == newFilament.Color					) newFilament.Color					= (s1_t)catalog.Color				.push_back(::llc::label(spoolData.Color		));
	if(-1 == newFilament.Notes					) newFilament.Notes					= (s1_t)catalog.Notes				.push_back(::llc::label(spoolData.Notes		));
	if(-1 == newFilament.Density				) newFilament.Density				= (s1_t)catalog.Density				.push_back(spoolData.Density				);
	if(-1 == newFilament.Diameter				) newFilament.Diameter				= (s1_t)catalog.Diameter				.push_back(spoolData.Diameter				);
	if(-1 == newFilament.SpoolSize				) newFilament.SpoolSize				= (s1_t)catalog.SpoolSize			.push_back(spoolData.SpoolSize				);
	if(-1 == newFilament.MaxDryingTemperature	) newFilament.MaxDryingTemperature	= (s1_t)catalog.MaxDryingTemperature	.push_back(spoolData.MaxDryingTemperature	);
	newFilament.TimestampLoaded			= timeLoaded;
	newFilament.TimestampUnloaded		= timeUnloaded;
	newFilament.TimestampDryed			= timeDryed;
	return history
		? catalog.FilamentHistory.push_back(newFilament)
		: catalog.FilamentLoaded .push_back(newFilament)
		;
}

llc::err_t dry::catalogRemove		(::dry::SSpoolCatalog & catalog, s2_t index) {
	::dry::SSpool							oldFilament			= catalog.FilamentLoaded[index];
	oldFilament.TimestampUnloaded		= time(0);
	catalog.FilamentHistory.push_back(oldFilament);
	return catalog.FilamentLoaded.remove(index);
}

sttc llc::err_t				jsonArrayFromFilamentView	(::dry::SSpoolCatalog & catalog, ::llc::view<cnst ::dry::SSpool> filaments, ::llc::string & output) {
	output.push_back('[');
	::llc::string				bufferFormat				= {};
	for(u2_t  iFilament = 0; iFilament < filaments.size(); ++iFilament) {
		::dry::SSpool							filament					= filaments[iFilament];
		bufferFormat.resize(1024 * 16);
		s2_t									newSize						= sprintf_s(bufferFormat.Data, bufferFormat.size(),
			"\n\t{ \"unique_id\"             : %llu"
			"\n\t, \"brand\"                 : \"%s\""
			"\n\t, \"material\"              : \"%s\""
			"\n\t, \"color\"                 : \"%s\""
			"\n\t, \"density\"               : %f"
			"\n\t, \"diameter\"              : %f"
			"\n\t, \"spool_size\"            : %u"
			"\n\t, \"max_drying_temperature\": %u"
			"\n\t, \"loaded\"                : %llu"
			"\n\t, \"unloaded\"              : %llu"
			"\n\t, \"dried\"                 : %llu"
			"\n\t, \"notes\"                 : \"%s\""
			"\n\t}"
			, filament.UniqueId
			, ::llc::string(catalog.Brand		[filament.Brand		]).begin()
			, ::llc::string(catalog.Material	[filament.Material	]).begin()
			, ::llc::string(catalog.Color		[filament.Color		]).begin()
			, catalog.Density				[filament.Density				]
			, catalog.Diameter				[filament.Diameter				]
			, catalog.SpoolSize				[filament.SpoolSize				]
			, catalog.MaxDryingTemperature	[filament.MaxDryingTemperature	]
			, filament.TimestampLoaded
			, filament.TimestampUnloaded
			, filament.TimestampDryed
			, ::llc::string(catalog.Notes		[filament.Notes		]).begin()
			);

		bufferFormat.resize(newSize);
		output.append(bufferFormat);

		if(iFilament < filaments.size() - 1)
			output.push_back(',');
	}
	output.push_back(']');
	return 0;
}

llc::err_t dry::catalogSave		(::dry::SSpoolCatalog & catalog, ::llc::vcst_t filename) {
	::llc::string							jsonString				= {};
	::llc::append_strings(jsonString, "{ \"loaded\" : ");
	::jsonArrayFromFilamentView(catalog, catalog.FilamentLoaded, jsonString);
	if(catalog.FilamentHistory.size()) {
		::llc::append_strings(jsonString, "\n, \"history\" : ");
		::jsonArrayFromFilamentView(catalog, catalog.FilamentHistory, jsonString);
	}
	::llc::append_strings(jsonString, "\n}");
	return ::llc::fileFromMemory(filename, jsonString);
}

llc::err_t dry::catalogLoad		(::dry::SSpoolCatalog & catalog, ::llc::vcst_t filename) {
	{ if_fail_fef(::llc::jsonFileRead(catalog.JSONData, filename), "Failed to load filament catalog file: '%.*s'.", LLC_VIEW_ARGS(filename)); }
	cnst ::llc::SJSONReader				& reader				= catalog.JSONData.Reader;
	cnst s2_t							indexHistory			= ::llc::jsonObjectValueGet(reader, 0, "history");
	sttc cnst	::llc::vcst_t				keys	[]				= {"loaded", "history"};
	for(u2_t  iKey = 0; iKey < ::llc::size(keys); ++iKey) {
		cnst s2_t							indexValue				= ::llc::jsonObjectValueGet(reader, 0, keys[iKey]);
		if_true_cef(0 > indexValue, "'%.*s' node not found in '%.*s'", LLC_VIEW_ARGS(keys[iKey]), LLC_VIEW_ARGS(filename)) else {}
		for(u2_t  iFilament = 0, countFilaments = ::llc::jsonArraySize(reader, indexValue); iFilament < countFilaments; ++iFilament) {
			cnst s2_t							jsonIndexFilament			= ::llc::jsonArrayValueGet(reader, indexValue, iFilament);
			::dry::SSpoolData						spoolData					= {};
			::llc::jsonObjectGetAsInteger(reader, jsonIndexFilament, "unique_id"             , spoolData.UniqueId                );
			::llc::jsonObjectGetAsString (reader, jsonIndexFilament, "brand"                 , spoolData.Brand                   );
			::llc::jsonObjectGetAsString (reader, jsonIndexFilament, "material"              , spoolData.Material                );
			::llc::jsonObjectGetAsString (reader, jsonIndexFilament, "color"                 , spoolData.Color                   );
			::llc::jsonObjectGetAsString (reader, jsonIndexFilament, "notes"                 , spoolData.Notes                   );
			::llc::jsonObjectGetAsDecimal(reader, jsonIndexFilament, "density"               , spoolData.Density                 );
			::llc::jsonObjectGetAsDecimal(reader, jsonIndexFilament, "diameter"              , spoolData.Diameter                );
			::llc::jsonObjectGetAsInteger(reader, jsonIndexFilament, "spool_size"            , spoolData.SpoolSize               );
			::llc::jsonObjectGetAsInteger(reader, jsonIndexFilament, "max_drying_temperature", spoolData.MaxDryingTemperature);
			::llc::s3_t							timeLoaded = 0, timeUnloaded = 0, timeDried = 0;
			::llc::jsonObjectGetAsInteger(reader, jsonIndexFilament, "loaded"                 , timeLoaded                        );
			::llc::jsonObjectGetAsInteger(reader, jsonIndexFilament, "unloaded"               , timeUnloaded                      );
			::llc::jsonObjectGetAsInteger(reader, jsonIndexFilament, "dried"                  , timeDried                         );
			cnst s2_t							indexFilament				= ::dry::catalogAdd(catalog
				, spoolData
				, timeLoaded
				, timeUnloaded
				, timeDried
				, indexValue == indexHistory
				);
			if_fail_cef(indexFilament, "Failed to add spool record to '%s' catalog.", (indexValue == indexHistory) ? "history" : "loaded");
		}
	}
	return 0;
}
