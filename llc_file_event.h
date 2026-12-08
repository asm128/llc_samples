#include "llc_event.h"
#include "llc_file.h"

#ifndef LLC_FILE_EVENT_H
#define LLC_FILE_EVENT_H

namespace llc {
	GDEFINE_ENUM_TYPE(FILE_EVENT, u0_t);
	GDEFINE_ENUM_VALUE(FILE_EVENT, WriteRange, 1);

	// One packet names a file and an exact byte range. Replaying it writes the same bytes.
	inline err_t fileEventWrite(SEvent<FILE_EVENT> & event, vcst_t name, u3_t offset, vcu0_t bytes) {
		event.Type = FILE_EVENT_WriteRange;
		if_fail_fe(saveView(event.Data, name));
		if_fail_fe(savePOD(event.Data, offset));
		if_fail_fe(saveView(event.Data, bytes));
		return 0;
	}

	inline err_t fileEventApply(const SEvent<FILE_EVENT> & event) {
		if(event.Type != FILE_EVENT_WriteRange)
			return 0;
		vcu0_t input = event.Data;
		vcst_t name = {};
		u3_t offset = {};
		vcu0_t bytes = {};
		if_fail_fe(loadView(input, name));
		if_fail_fe(loadPOD(input, offset));
		if_fail_fe(loadView(input, bytes));
		if_true_fe(input.size() || !name.size() || name.size() >= 256);
		if_true_fe(name.find('/') >= 0 || name.find('\\') >= 0 || name.find(':') >= 0 || name == "." || name == "..");
		sc_t filename[256] = {};
		memcpy(filename, name.begin(), name.size());
		FILE * file = {};
		if(fopen_s(file, vcst_t{filename}, "r+b"))
			if_fail_fe(fopen_s(file, vcst_t{filename}, "w+b"));
		if_true_fe(nullptr == file);
		cnst err_t seekResult = fseek(file, offset, FSEEK_SET);
		cnst bool writeFailed = 0 == seekResult && fwrite(bytes.begin(), 1, bytes.size(), file) != bytes.size();
		cnst int closeResult = fclose(file);
		if_true_fe(seekResult || writeFailed || closeResult);
		return 0;
	}
}

#endif
