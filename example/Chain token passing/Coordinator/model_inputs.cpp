#include "model_inputs.h"

static LinkReferenceTable references;	// References of every pair (filled dynamically)
static RawRow row;						// This cycle's observation in fixed positions
static float features[NUM_FEATURES];	// This cycle's 25 inputs

void initModelInputs(){
	initLinkReferences(references);
}

static void updatePair(const CycleData &data, uint8_t a, uint8_t b, const Chain &composition){
	int idx = cycleMeasureBetween(data, a, b);
	bool seen = (idx != -1);
	float distance = seen ? data.measurements[idx].distance : 0.0f;
	updateLinkReference(references, a, b, seen, distance, composition);
}

static void updateReferences(const CycleData &data, const Chain &comp, const Chain &observed){

	// Every link of the stored composition (not only the first RAW_LINKS) keeps its reference updated,
	// so that the composition analysis is independent of how many positions the model uses
	for(int i = 0; i + 1 < comp.length; i++) updatePair(data, comp.ids[i], comp.ids[i+1], comp);

	// Two-hop pairs (a node with its grandson): same calibration as the links (first measures, when they arrive)
	for(int i = 0; i + 2 < comp.length; i++) updatePair(data, comp.ids[i], comp.ids[i+2], comp);

	// Pairs of the observed chain that aren't in the stored composition (e.g. a new device, or one that replaces
	// another): calibrated too, with the same rules. They don't enter the model. Their table slots are the first
	// ones to be reused (they aren't in the composition)
	for(int step = 1; step <= 2; step++){
		for(int i = 0; i + step < observed.length; i++){
			uint8_t a = observed.ids[i], b = observed.ids[i+step];
			if(pairInComposition(comp, a, b)) continue;		// Already updated above
			updatePair(data, a, b, comp);
		}
	}
}

static void buildRow(const CycleData &data, const Chain &comp){

	// Maps this cycle's measures and IMU blocks to the fixed positions (c, w1..w4) of the composition

	row.cycle = data.cycle;
	row.time_ms = data.end_time_ms;
	row.duration_ms = data.duration_ms;

	for(int v = 0; v < RAW_VEHICLES; v++){
		row.position_used[v] = (v < comp.length);
		row.ids[v] = row.position_used[v] ? comp.ids[v] : 0;
	}

	// Links between consecutive positions
	for(int i = 0; i < RAW_LINKS; i++){
		int idx = -1;
		if(row.position_used[i] && row.position_used[i+1]) idx = cycleMeasureBetween(data, row.ids[i], row.ids[i+1]);
		row.link_seen[i] = (idx != -1);
		row.link_distance[i] = row.link_seen[i] ? data.measurements[idx].distance : 0.0f;
	}

	// Two-hop pairs (positions i and i+2): the grandson measures of the nodes, or the coordinator's own measure with w2
	for(int i = 0; i < RAW_PAIRS; i++){
		int idx = -1;
		if(row.position_used[i] && row.position_used[i+2]) idx = cycleMeasureBetween(data, row.ids[i], row.ids[i+2]);
		row.pair_seen[i] = (idx != -1);
		row.pair_distance[i] = row.pair_seen[i] ? data.measurements[idx].distance : 0.0f;
	}

	// IMU of each position (coordinator: its own IMU; nodes: the blocks received in the report). Only acc x and y
	for(int v = 0; v < RAW_VEHICLES; v++){

		float acc[2] = {0.0f, 0.0f};
		bool available = false;

		if(v == 0){ acc[0] = data.coordinator_acc[0]; acc[1] = data.coordinator_acc[1]; available = true; }
		else if(row.position_used[v]){
			int idx = cycleBlockOf(data, row.ids[v]);
			if(idx != -1){ acc[0] = data.blocks[idx].acc_x; acc[1] = data.blocks[idx].acc_y; available = true; }
		}

		row.imu_received[v] = available;
		for(int k = 0; k < 2; k++){
			// Rounded to the report's resolution (1 mm/s^2), so the coordinator's own values look like the nodes' ones
			row.acc[v][k] = available ? DW1000Ranging.decodeAcc(DW1000Ranging.encodeAcc(acc[k])) : 0.0f;
		}
	}
}

void updateModelInputs(const CycleData &data, const Chain &composition, const Chain &observed){

	updateReferences(data, composition, observed);	// 1) Before the inputs, so they include this cycle
	buildRow(data, composition);					// 2)
	computeFeatures(row, references, features);		// 3)
}

const RawRow& modelRow(){ return row; }
float* modelFeatures(){ return features; }
LinkReference* findModelReference(uint8_t a, uint8_t b){ return findLinkReference(references, a, b); }

bool modelReferencesCalibrating(){

	for(int step = 1; step <= 2; step++){				// step 1: links (i, i+1); step 2: pairs (i, i+2)
		for(int i = 0; i + step < RAW_VEHICLES; i++){
			if(!row.position_used[i] || !row.position_used[i+step]) continue;
			LinkReference* ref = findLinkReference(references, row.ids[i], row.ids[i+step]);
			if(ref != nullptr && !ref->fixed && ref->num_samples > 0) return true;
		}
	}
	return false;
}
