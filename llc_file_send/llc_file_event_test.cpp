#include "../llc_file_event.h"
#include <cstdio>
#include <cstring>

int main() {
	cnst ::llc::u0_t first[] = {'A', 'B', 'C', 'D'};
	cnst ::llc::u0_t second[] = {'X', 'Y'};
	::llc::SEvent<::llc::FILE_EVENT> event;
	::llc::au0_t wire;
	::llc::vcu0_t input;
	::llc::SEvent<::llc::FILE_EVENT> received;
	if(::llc::fileEventWrite(event, "_llc_file_event_test.bin", 0, first) < 0 || event.Save(wire) < 0)
		return 1;
	input = wire;
	if(received.Load(input) < 0 || ::llc::fileEventApply(received) < 0 || ::llc::fileEventApply(received) < 0)
		return 2;
	event.Data.clear(); wire.clear();
	if(::llc::fileEventWrite(event, "_llc_file_event_test.bin", 1, second) < 0 || event.Save(wire) < 0)
		return 3;
	input = wire;
	if(received.Load(input) < 0 || ::llc::fileEventApply(received) < 0 || ::llc::fileEventApply(received) < 0)
		return 4;
	FILE * file = fopen("_llc_file_event_test.bin", "rb");
	if(!file)
		return 5;
	char actual[5] = {};
	cnst size_t count = fread(actual, 1, 5, file);
	fclose(file);
	remove("_llc_file_event_test.bin");
	return count == 4 && !memcmp(actual, "AXYD", 4) ? 0 : 6;
}
