#include "llc_string.h"

#ifndef LLC_FILE_SERVER_PATH_H
#define LLC_FILE_SERVER_PATH_H

namespace llc_file_server {
	inline bool pathAllowed(::llc::vcst_t path) {
		if(!path.size() || path[0] == '/')
			return false;
		::llc::u2_t segmentStart = 0;
		for(::llc::u2_t i = 0; i <= path.size(); ++i) {
			if(i < path.size() && (path[i] == '\\' || path[i] == ':' || path[i] == 0))
				return false;
			if(i == path.size() || path[i] == '/') {
				::llc::vcst_t segment = {path.begin() + segmentStart, i - segmentStart};
				if(segment == "..")
					return false;
				segmentStart = i + 1;
			}
		}
		return true;
	}
}

#endif
