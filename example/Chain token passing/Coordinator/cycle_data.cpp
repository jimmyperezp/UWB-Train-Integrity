#include "cycle_data.h"

int cycleMeasureBetween(const CycleData &data, uint8_t a, uint8_t b){

	// Same search as the coordinator's measures table: the first entry of the pair (in any direction),
	// only if it was measured this cycle
	for(int i = 0; i < data.amount_measurements; i++){
		const Measurement &m = data.measurements[i];
		if((m.short_addr_origin == a && m.short_addr_dest == b) || (m.short_addr_origin == b && m.short_addr_dest == a)){
			return m.active ? i : -1;
		}
	}
	return -1;
}

int cycleBlockOf(const CycleData &data, uint8_t short_addr){

	for(int i = 0; i < data.amount_blocks; i++){
		if(data.blocks[i].addr == short_addr) return i;
	}
	return -1;
}
