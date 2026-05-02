// This code should be split into multiple files in the future.

#include <iostream>
#include <fstream>
#include <vector>
#include <cstring>
#include <cstdint>
#define _USE_MATH_DEFINES
#include <cmath>
#include <chrono>
#include <algorithm>
#include <unistd.h>

#define SAMPLERATE 44'100 // Sample rate of the output WAV file
#define BASE_TONE 440.0 // Tuning
#define TIME_UNIT 20160 // Number of samples per beat; should be well divisible
// 20160 = 2^6 * 3^2 * 5 * 7



// I wrote my own random generator, because I want full 32 bits of random numbers
uint32_t last_rand;
uint32_t rand_a; // Do call u32_srand() first
uint32_t rand_c;
inline void u32_srand(uint64_t seed)
{
	rand_a = (seed & 0xff'ff'ff'fc) + 1; // Ensure a = 1 mod 4
	rand_c = (seed >> 32) | 1; // Ensure odd
	last_rand = rand_c; // So that the next is not only determined by c; bring in more variety
}
uint32_t u32_rand()
{
	last_rand = last_rand * rand_a + rand_c;
	return last_rand;
}
uint32_t roughly_gauss_c() // Peak of the distribution at 2^31. Standard deviation: ~2.8 * 2^28
{
	uint32_t rand = u32_rand();
	return (__builtin_popcount(rand) << 27) + (rand >> 5);
}
uint32_t roughly_gauss_0() // Peak of the distribution at 0. Standard deviation: ~2.8 * 2^29
{
	uint32_t rand = u32_rand();
	uint32_t popcount = __builtin_popcount(rand);
	if(popcount < 16)
		popcount = 32 - popcount;
	popcount -= 16;
	return (popcount << 28) + (rand >> 4);
}



namespace harmony
{
	// Dissonances
	double *dissonances;
	void load_dissonances()
	{
		std::ifstream dissonances_file("dissonance_wellTemperament_16octaves.bin", std::ios::binary | std::ios::ate);
		size_t file_size = dissonances_file.tellg();
		dissonances = (double*) malloc((32 * 12 + 1) * sizeof(double));
		dissonances_file.seekg(0, std::ios::beg);
		dissonances_file.read((char*) dissonances, file_size);
		dissonances_file.close();
		dissonances += (16 * 12);
	}

	void unload_dissonances()
	{
		free(dissonances - (16 * 12));
	}



	// Two-tone complexity models

	uint32_t complexity_ptolemaic(int16_t pitch_d)
	{
		static const uint8_t OCTAVE_LOCAL_NONTWO[12] = {
			0, // Unison
			8, // Minor second (16:15)
			6, // Major second (9:8)
			8, // Minor third (6:5)
			5, // Major third (5:4)
			3, // Perfect fourth (4:3)
			11, // The one in between (45:32 or 64:45; I'm picking the first)
			3, // Perfect fifth (3:2)
			5, // Minor sixth (8:5)
			8, // Major sixth (5:3)
			6, // Minor seventh (16:9)
			8, // Major seventh (15:8)
		};
		static const int8_t OCTAVE_LOCAL_TWOES[12] = {
			0, // Unison
			4, // Minor second (16:15)
			-3, // Major second (9:8)
			1, // Minor third (6:5)
			-2, // Major third (5:4)
			2, // Perfect fourth (4:3)
			-5, // The one in between (45:32 or 64:45; I'm picking the first)
			-1, // Perfect fifth (3:2)
			3, // Minor sixth (8:5)
			0, // Major sixth (5:3)
			4, // Minor seventh (16:9)
			-3, // Major seventh (15:8)
		};

		uint8_t octave_relative = (pitch_d >= 0) ? (pitch_d % 12) : (pitch_d % 12 + 12);
		int16_t octaves = (pitch_d - octave_relative) / 12;
		return (OCTAVE_LOCAL_NONTWO[octave_relative] + (2 * abs(octaves + OCTAVE_LOCAL_TWOES[octave_relative]))) * 0x8'00; // Scale so that the maximum is about 0x1'00'00
	}


	uint32_t complexity_dissonance(int16_t pitch_d)
	{
		return (uint32_t) (dissonances[pitch_d] * 0x1'00'00);
	}



	void generate_simple_target_relative_complexities(uint16_t pitch_range, uint32_t *target_relative_complexities)
	{
		const uint16_t cutoff_size = 16; // NOTE: if you change this number from 16, the sum formula will not work.
		for(uint16_t i = 0; i < std::min(cutoff_size, (uint16_t) (pitch_range / 2)); i++)
			target_relative_complexities[i] = ((uint32_t) i << 12) + (1 << 11);
		for(uint16_t i = std::min(16, pitch_range / 2); i < std::max(pitch_range - 16, pitch_range / 2); i++)
			target_relative_complexities[i] = 1 << 16;
		for(uint16_t i = std::max(pitch_range - 16, pitch_range / 2); i < pitch_range; i++)
			target_relative_complexities[i] = (((uint32_t) pitch_range - i) << 12) - (1 << 11);

		// Scale the target relative complexities so that they sum up to 2^32
		uint64_t target_complexity_sum = (pitch_range >= 32) ? ((uint64_t) pitch_range * 0x1'00'00 - (0x1'00'00 * 16)) : ((uint64_t) pitch_range * 0x1'00'00 - ((pitch_range & 1) ? ((pitch_range-1) * (pitch_range+1) * 0x4'00) : (pitch_range * pitch_range * 0x4'00)));
		/*uint64_t target_complexity_sum = 0;
		for(uint16_t i = 0; i < pitch_range; i++)
			target_complexity_sum += target_relative_complexities[i];*/

		for(uint16_t i = 0; i < pitch_range; i++)
			target_relative_complexities[i] = ((uint64_t) target_relative_complexities[i] << 32) / target_complexity_sum;
	}


	void initialize_simple_weights(uint16_t pitch_range, uint32_t *target_relative_complexities, uint32_t *weights)
	{
		for(uint16_t i = 0; i < pitch_range; i++)
			weights[i] = (((uint64_t) roughly_gauss_0() + (3 << 28)) * target_relative_complexities[i]) >> 31;
		uint64_t sum = 0;
		for(uint16_t i = 0; i < pitch_range; i++)
			sum += weights[i];
		uint64_t mul = ((((uint64_t) 1 << 63) / sum) << 1) + ((((uint64_t) 1 << 63) % sum >= (sum / 2)) ? 1 : 0); // Emulate the division of 2^64 by sum on 64-bit machines
		for(uint16_t i = 0; i < pitch_range; i++)
		weights[i] = (weights[i] * mul) >> 32;
	}


	uint32_t evaluate_complexity(uint16_t pitch_range, uint32_t *weights)
	{
		uint64_t complexity = 0;
		for(uint16_t tone_a = 0; tone_a < pitch_range; tone_a++)
			for(uint16_t tone_b = 0; tone_b < pitch_range; tone_b++)
				complexity += (((uint64_t) weights[tone_a] * weights[tone_b]) >> 32) * complexity_dissonance((int16_t) tone_a - tone_b);
		return complexity >> 16;
	}


	void improve_harmony(uint16_t pitch_range, uint32_t target_complexity, uint32_t *target_relative_complexities, uint32_t *source_weights, uint32_t *target_weights)
	{
		for(uint16_t current_tone = 0; current_tone < pitch_range; current_tone++) {
			uint64_t current_complexity = 0;
			for(uint16_t tone2 = 0; tone2 < pitch_range; tone2++)
				current_complexity += (((uint64_t) source_weights[current_tone] * source_weights[tone2]) >> 32) * complexity_dissonance((int16_t) current_tone - tone2);
			current_complexity /= target_relative_complexities[current_tone];
			current_complexity <<= 17;
			//if(current_complexity > target_complexity)
			target_weights[current_tone] += ((int64_t) target_complexity - current_complexity) >> 8;
		}
	}



	// TODO: In the future, I'd like to implement an early stop so not all the iterations have to occur. That's why it's called `iteration_limit` rather than `iteration_count`.
	uint32_t *generate_harmony(uint16_t pitch_range, uint32_t target_complexity, uint32_t iteration_limit, uint32_t *target_relative_complexities = NULL, uint32_t *weights = NULL, bool custom_initial_weights = false)
	{
		// Ensure target relative complexities are defined
		bool target_relative_complexities_defined = true;
		if(!target_relative_complexities) {
			target_relative_complexities_defined = false;
			target_relative_complexities = (uint32_t*) malloc(pitch_range * sizeof(uint32_t));
			generate_simple_target_relative_complexities(pitch_range, target_relative_complexities);
		}


		// Ensure weights are allocated and initialized
		bool weights_allocated = true;
		if(!weights) {
			weights_allocated = false;
			weights = (uint32_t*) malloc(pitch_range * sizeof(uint32_t));
		}
		if((!weights_allocated) || (!custom_initial_weights))
			initialize_simple_weights(pitch_range, target_relative_complexities, weights);

		uint32_t *weights2 = (uint32_t*) malloc(pitch_range * sizeof(uint32_t));


		uint32_t iteration_i; // Keep the variable so that we know the number of iterations that actually occured
		for(iteration_i = 0; iteration_i < iteration_limit; iteration_i++) {
			memcpy(weights2, weights, pitch_range * sizeof(uint32_t));

			improve_harmony(pitch_range, target_complexity, target_relative_complexities, weights, weights2);

			// Scale to sum up to 2^32
			uint64_t sum = 0;
			for(uint16_t i = 0; i < pitch_range; i++)
				sum += weights2[i];
			uint64_t mul = ((((uint64_t) 1 << 63) / sum) << 1) + ((((uint64_t) 1 << 63) % sum >= (sum / 2)) ? 1 : 0); // Emulate the division of 2^64 by `sum` on 64-bit machines
			for(uint16_t i = 0; i < pitch_range; i++)
				weights2[i] = (weights2[i] * mul) >> 32;

			// Swap
			uint32_t *tmp = weights;
			weights = weights2;
			weights2 = tmp;
		}

		std::cout << "Iteration count: " << iteration_i << '\n';
		if(iteration_i & 1) {
			uint32_t *tmp = weights;
			weights = weights2;
			weights2 = tmp;
			memcpy(weights, weights2, pitch_range * sizeof(uint32_t));
		}


		if(!target_relative_complexities_defined)
			free(target_relative_complexities);
		free(weights2);


		return weights;
	}



	struct Link
	{
		uint16_t a, b;
		uint32_t target_relation;
	};


	uint32_t evaluate_relation(uint16_t pitch_range, uint32_t *weights_a, uint32_t *weights_b)
	{
		uint32_t relation = 0;
		for(uint16_t i = 0; i < pitch_range; i++)
			relation += (uint32_t) sqrt((uint64_t) weights_a[i] * weights_b[i]);
		return relation;
	}


	void iterate_link(Link link, uint16_t pitch_range, uint32_t *source_weights, uint32_t *target_weights)
	{
		uint32_t *source_a = source_weights + ((uint32_t) link.a * pitch_range);
		uint32_t *source_b = source_weights + ((uint32_t) link.b * pitch_range);
		uint32_t *target_a = target_weights + ((uint32_t) link.a * pitch_range);
		uint32_t *target_b = target_weights + ((uint32_t) link.b * pitch_range);

		uint32_t relation = 0;
		for(uint16_t i = 0; i < pitch_range; i++)
			relation += (uint32_t) sqrt((uint64_t) source_a[i] * source_b[i]);

		for(uint16_t i = 0; i < pitch_range; i++) {
			uint16_t sqrt_a = (uint16_t) sqrt(source_a[i]);
			uint16_t sqrt_b = (uint16_t) sqrt(source_b[i]);
			if(sqrt_a && sqrt_b) {
				target_a[i] += (((int64_t) link.target_relation - relation) * sqrt_a * sqrt_b) >> 36;
				target_b[i] += (((int64_t) link.target_relation - relation) * sqrt_a * sqrt_b) >> 36;
			}
		}
	}



	uint32_t *generate_harmonies(uint16_t harmony_count, uint16_t pitch_range, uint32_t target_complexity, uint32_t iteration_limit, uint32_t link_count, Link *links, uint32_t *target_relative_complexities = NULL, uint32_t *weights = NULL, bool custom_initial_weights = false, bool print = true)
	{
		// Ensure target relative complexities are defined
		bool target_relative_complexities_defined = true;
		if(!target_relative_complexities) {
			target_relative_complexities_defined = false;
			target_relative_complexities = (uint32_t*) malloc(pitch_range * sizeof(uint32_t));
			generate_simple_target_relative_complexities(pitch_range, target_relative_complexities);
		}


		// Ensure weights are allocated and initialized
		bool weights_allocated = true;
		if(!weights) {
			weights_allocated = false;
			weights = (uint32_t*) malloc((uint32_t) pitch_range * harmony_count * sizeof(uint32_t));
		}
		if((!weights_allocated) || (!custom_initial_weights))
			for(uint16_t i = 0; i < harmony_count; i++)
				initialize_simple_weights(pitch_range, target_relative_complexities, weights + ((uint32_t) i * pitch_range));

		uint32_t *weights2 = (uint32_t*) malloc((uint32_t) pitch_range * harmony_count * sizeof(uint32_t));


		uint32_t iteration_i; // Keep the variable so that we know the number of iterations that actually occured
		for(iteration_i = 0; iteration_i < iteration_limit; iteration_i++) {
			memcpy(weights2, weights, (uint32_t) pitch_range * harmony_count * sizeof(uint32_t));

			for(uint16_t i = 0; i < harmony_count; i++)
				improve_harmony(pitch_range, target_complexity, target_relative_complexities, weights + ((uint32_t) i * pitch_range), weights2 + ((uint32_t) i * pitch_range));

			for(uint32_t i = 0; i < link_count; i++)
				iterate_link(links[i], pitch_range, weights, weights2);

			if(print && (iteration_i % 512 == 0)) {
				for(uint16_t harmony_i = 0; harmony_i < harmony_count; harmony_i++) {
					uint32_t *curr_weights = weights + ((uint32_t) harmony_i * pitch_range);
					for(uint16_t i = 0; i < pitch_range; i++) {
						std::cout << i << '\t';
						for(int index = 0; index < (curr_weights[i] >> 22); index++) {
							if(!(index & 0x3f))
								std::cout << '|';
							else if(!(index & 0xf))
								std::cout << ' ';
							else if(!(index & 3))
								std::cout << '-';
							std::cout << '#';
						}
						std::cout << '\n';
					}
					std::cout << "--------\n";
				}
			}

			// Scale to sum up to 2^32
			for(uint16_t harmony_i = 0; harmony_i < harmony_count; harmony_i++) {
				uint32_t *curr_weights2 = weights2 + ((uint32_t) harmony_i * pitch_range);
				uint64_t sum = 0;
				for(uint16_t i = 0; i < pitch_range; i++)
					sum += curr_weights2[i];
				uint64_t mul = ((((uint64_t) 1 << 63) / sum) << 1) + ((((uint64_t) 1 << 63) % sum >= (sum / 2)) ? 1 : 0); // Emulate the division of 2^64 by `sum` on 64-bit machines
				for(uint16_t i = 0; i < pitch_range; i++)
					curr_weights2[i] = (curr_weights2[i] * mul) >> 32;
			}

			// Swap
			uint32_t *tmp = weights;
			weights = weights2;
			weights2 = tmp;
		}

		if(iteration_i & 1) { // Swap one last time
			uint32_t *tmp = weights;
			weights = weights2;
			weights2 = tmp;
			memcpy(weights, weights2, (uint32_t) pitch_range * harmony_count * sizeof(uint32_t));
		}


		if(!target_relative_complexities_defined)
			free(target_relative_complexities);
		free(weights2);


		return weights;
	}
}



namespace structure
{
	// Rhythmic structure generation
	// TODO: add parallel trees
	struct Group // Meant to have a bunch of these in an array; that's why it has a fixed length, and indices instead of pointers
	{
		uint16_t parent;
		uint8_t subgroup_count;
		uint8_t level;
		uint16_t end;
		uint16_t unit_count;
	};

	struct FwTreeLevel
	{
		uint16_t group; // An index of a Group
		uint16_t *previous_groups; // UINT16_MAX for none
		// Is indexed by the level along which it is the previous -- that means, for example, for level 2, two starting elements are actually unused (in most cases, they belong to the lower groups).
		uint8_t subgroup_count;
		uint8_t subgroup_i;
		uint32_t ref_weight;
		//uint32_t consistency_effect; // How much probability it has to change the number of subgroups in a lower level for it to match the corresponding group of that level
		uint32_t changiness; // How much it changes the values of the less-significant levels + how much probability there is to make things different when going to the next group of this level
	};


	Group *forward_tree(uint32_t structure_complexity, uint8_t tree_depth, uint16_t *structure_size)
	{
		std::vector<Group> structure;
		structure.resize(tree_depth);
		FwTreeLevel *structure_stack = (FwTreeLevel*) malloc((tree_depth + 1) * sizeof(FwTreeLevel)); // Fortran-ordered; eg. the first element is of the least significant level; the one that changes the most often. Also, it's one deeper for an easier stop condition.
		uint16_t *previous_groups = (uint16_t*) malloc((uint16_t) tree_depth * (tree_depth+1) / 2 * sizeof(uint16_t));
		for(uint16_t i = 0; i < ((uint16_t) tree_depth * (tree_depth+1) / 2); i++)
			previous_groups[i] = UINT16_MAX;
		uint16_t *curr_prev_groups = previous_groups;
		for(uint8_t i = 0; i < tree_depth; i++) {
			uint8_t subgroup_count = (uint8_t) ((roughly_gauss_0() + (3 << 28)) >> 29);
			structure[tree_depth - i - 1].parent = tree_depth - i - 2; // Will be UINT16_MAX for root
			structure[tree_depth - i - 1].subgroup_count = subgroup_count;
			structure[tree_depth - i - 1].level = i;
			// .end is left uninitialized
			structure[tree_depth - i - 1].unit_count = 0; // At this point in time, it'll contain the start beat, the length will be determined when it's closed
			//                    group                           previous_group    subgroup_count  subgroup_i ref_weight                 changiness
			structure_stack[i] = {(uint8_t) (tree_depth - i - 1), curr_prev_groups, subgroup_count, 0,         ~(roughly_gauss_0() >> 1), u32_rand() >> (32 - i)};
			curr_prev_groups += tree_depth - i - 1;
		}
		//                             group       previous_group    subgroup_count subgroup_i ref_weight changiness
		structure_stack[tree_depth] = {UINT16_MAX, curr_prev_groups, 2,             0,         0,         0}; // Why two subgroups? So that it doesn't go into the higher level when incremented and can act as a stop condition.
		uint16_t structure_total_i = tree_depth;
		uint16_t unit_i = 0; // e.g. the number of units/beats that have passed so far

		while(!structure_stack[tree_depth].subgroup_i) {
			unit_i += structure[structure_stack[0].group].subgroup_count;

			uint8_t increment_level;
			for(increment_level = 1; structure_stack[increment_level].subgroup_i == structure_stack[increment_level].subgroup_count-1; increment_level++); // We start here with increment_level at 1 because the level-0 one has already been sorted out by incrementing the beat count.
			structure_stack[increment_level].subgroup_i++;

			if(increment_level != tree_depth) { // If increment_level was the tree depth -- well that's used for the stop condition.
				increment_level--;
				FwTreeLevel& level = structure_stack[increment_level];
				uint16_t this_branch_end = structure_total_i;
				structure[level.group].end = this_branch_end;
				structure[level.group].unit_count = unit_i - structure[level.group].unit_count; // Up to this point, unit_count has held the start unit index. Here, when enclosing the group, we calculate the actual unit count.

				level.previous_groups[increment_level] = level.group;
				for(uint8_t i = increment_level+1; i < tree_depth; i++)
					if(level.previous_groups[i] != UINT16_MAX) {
						uint16_t follow_i = structure[level.previous_groups[i]].end;
						level.previous_groups[i] = (structure[follow_i].level == increment_level) ? follow_i : UINT16_MAX;
					}

				uint8_t subgroup_count = (uint8_t) ((roughly_gauss_0() + (3 << 28)) >> 29);
				for(uint8_t i = tree_depth-1; (i >= increment_level) && (i != UINT8_MAX); i--)
					if((level.previous_groups[i] != UINT16_MAX) && (u32_rand() < structure_stack[i].ref_weight))
						subgroup_count = structure[level.previous_groups[i]].subgroup_count;

				structure.push_back((Group) {structure_stack[increment_level+1].group, subgroup_count, increment_level, 0, unit_i}); // .end is left uninitialized
				level.group = structure_total_i++;
				level.subgroup_count = subgroup_count;
				level.subgroup_i = 0;

				for(uint8_t level_i = increment_level-1; level_i != UINT8_MAX; level_i--) {
					FwTreeLevel& level = structure_stack[level_i];
					structure[structure_stack[level_i].group].end = this_branch_end;
					structure[structure_stack[level_i].group].unit_count = unit_i - structure[structure_stack[level_i].group].unit_count; // Up to this point, unit_count has held the start unit index. Here, when enclosing the group, we calculate the actual unit count.

					for(uint8_t i = level_i; i < increment_level; i++)
						level.previous_groups[i] = UINT16_MAX;
					for(uint8_t i = increment_level; i < tree_depth; i++) {
						uint16_t higher_up = structure_stack[level_i+1].previous_groups[i];
						level.previous_groups[i] = (higher_up == UINT16_MAX) ? UINT16_MAX : (higher_up + 1);
					}

					uint8_t subgroup_count = (uint8_t) ((roughly_gauss_0() + (3 << 28)) >> 29);
					for(int i = tree_depth-1; i >= level_i; i--)
						if((level.previous_groups[i] != UINT16_MAX) && (u32_rand() < structure_stack[i].ref_weight))
							subgroup_count = structure[level.previous_groups[i]].subgroup_count;

					structure.push_back((Group) {structure_stack[level_i+1].group, subgroup_count, level_i, 0, unit_i}); // .end is left uninitialized
					level.group = structure_total_i++;
					level.subgroup_count = subgroup_count;
					level.subgroup_i = 0;

				}
			}

			else
				for(uint8_t i = 0; i < tree_depth; i++) {
					structure[structure_stack[i].group].end = structure_total_i;
					structure[structure_stack[i].group].unit_count = unit_i - structure[structure_stack[i].group].unit_count;
				}
		}

		free(previous_groups);

		*structure_size = structure.size();
		Group *output = (Group*) malloc(structure.size() * sizeof(Group));
		memcpy(output, structure.data(), structure.size() * sizeof(Group));

		return output;
	}

	using harmony::Link;

	Link *setup_harmony(uint16_t structure_size, uint8_t tree_depth, Group *structure, uint8_t cutoff, uint32_t min_relation, uint32_t max_relation, uint16_t *harmony_count, uint32_t *link_count)
	{
		std::vector<Link> prev_links; // Propagate the links through levels
		std::vector<Link> next_links;
		// The links, at this point, will contain group indices instead of harmony indices -- that'll be changed later

		for(uint8_t level = tree_depth; level > cutoff; level--) { // Do the cutoff level separately
			// level = 1 means we are dealing with links in between neighboring level-0 groups within the same level-1 group
			// First, propagate the links from prev_links
			for(const Link& prev : prev_links) {
				uint16_t a = prev.a + 1; // Add 1 to move to the lower level
				uint16_t b = prev.b + 1;
				for(uint8_t i = 0; i < std::min(structure[prev.a].subgroup_count, structure[prev.b].subgroup_count); i++) {
					next_links.push_back((Link) {a, b, prev.target_relation});
					a = structure[a].end;
					b = structure[b].end;
				}
			}

			// Next, add new links for our level
			uint32_t curr_level_relation = ((((uint64_t) max_relation - min_relation) * u32_rand()) >> 32) + min_relation;
			for(uint16_t group_i = 0; group_i < structure_size; group_i++) {
				Group group = structure[group_i];
				if(group.level == level) {
					if(group.subgroup_count > 1) {
						uint16_t sub = group_i + 1;
						for(uint16_t sub2 = structure[group_i + 1].end; sub2 < group.end; sub2 = structure[sub].end) {
							next_links.push_back((Link) {sub, sub2, curr_level_relation});
							sub = sub2;
						}
					}
					group_i = group.end; // Optimization, would have ran the same without it
				}
			}

			std::swap(prev_links, next_links);
			next_links.clear();
		}

		uint16_t *group_harmonies = (uint16_t*) malloc(structure_size * sizeof(uint16_t)); // Only initialized on cutoff-level group positions
		// From now on, the "a" and "b" of the links will actually refer to harmonies, not groups. The above array will be used to map that.
		uint16_t harmony_i = 0;
		// Start with level-0 links while filling in the group_harmonies lookup table
		uint32_t curr_level_relation = ((((uint64_t) max_relation - min_relation) * u32_rand()) >> 32) + min_relation;
		// Now do the relations within the same cutoff-level group
		for(uint16_t group_i = 0; group_i < structure_size; group_i++)
			if(structure[group_i].level == cutoff) {
				for(uint8_t i = 0; i < structure[group_i].subgroup_count-1; i++)
					next_links.push_back((Link) {(uint16_t) (harmony_i + i), (uint16_t) (harmony_i + i + 1), curr_level_relation});
				group_harmonies[group_i] = harmony_i;
				harmony_i += structure[group_i].subgroup_count;
			}
		// Propagate the links for the final time
		for(const Link& prev : prev_links)
			for(uint8_t i = 0; i < std::min(structure[prev.a].subgroup_count, structure[prev.b].subgroup_count); i++)
				next_links.push_back((Link) {(uint16_t) (group_harmonies[prev.a] + i), (uint16_t) (group_harmonies[prev.b] + i), prev.target_relation});
		free(group_harmonies);

		*link_count = next_links.size();
		*harmony_count = harmony_i;
		Link *output = (Link*) malloc(next_links.size() * sizeof(Link));
		memcpy(output, next_links.data(), next_links.size() * sizeof(Link));

		return output;
	}
}



// Sound file stuff
struct WavHeader
{
	char RIFF[4];
	uint32_t file_size; // Full size since WAVE (inclusive)
	char WAVE[4];
	char FMT[4];
	uint32_t format_size; // Bytes for the format chunk
	uint16_t format;
	uint16_t channels;
	uint32_t samplerate;
	uint32_t byterate;
	uint16_t block_align;
	uint16_t sample_size;
	char DATA[4];
	uint32_t data_size;

	WavHeader(uint16_t time_units, uint16_t sample_size = 2)
	{
		memcpy(this->RIFF, "RIFF", 4); // Memcpy a string literal to avoid the 0 at the end of cstring
		this->file_size = time_units * TIME_UNIT * sample_size + 36;
		memcpy(this->WAVE, "WAVE", 4);
		memcpy(this->FMT, "fmt ", 4);
		this->format_size = 16;
		this->format = 1; // PCM
		this->channels = 1;
		this->samplerate = SAMPLERATE;
		this->byterate = sample_size * SAMPLERATE;
		this->block_align = sample_size;
		this->sample_size = sample_size * 8;
		memcpy(this->DATA, "data", 4);
		this->data_size = time_units * TIME_UNIT * sample_size;
	}
};

void add_tone(int16_t pitch, uint32_t start, uint32_t end, uint16_t volume, uint16_t instrument, int16_t *instruments, int16_t *target)
{
	const uint16_t SAMPLES_PER_PERIOD = (uint16_t) (SAMPLERATE / BASE_TONE / pow(2, pitch / 12.));
	uint32_t i = start;
	for(; i < start + (volume >> 8); i++) // Yes, these *do* break when (volume / 128) > (end - start), but it isn't *that* fatal
		target[i] += (((int32_t) instruments[instrument * 1024 + ((i % SAMPLES_PER_PERIOD) * 1024 / SAMPLES_PER_PERIOD)]) * (i - start)) >> 8;
	for(; i < end - (volume >> 8); i++)
		target[i] += (((int32_t) instruments[instrument * 1024 + ((i % SAMPLES_PER_PERIOD) * 1024 / SAMPLES_PER_PERIOD)]) * volume) >> 16;
	for(; i < end; i++)
		target[i] += (((int32_t) instruments[instrument * 1024 + ((i % SAMPLES_PER_PERIOD) * 1024 / SAMPLES_PER_PERIOD)]) * (end - i)) >> 8;
}



// Prime numbers if anybody cares
uint32_t *primes;
void load_primes()
{
	std::ifstream primes_file("primes16777216_uint32.bin", std::ios::binary | std::ios::ate);
	size_t file_size = primes_file.tellg();
	primes = (uint32_t*) malloc(file_size);
	primes_file.seekg(0, std::ios::beg);
	primes_file.read((char*) primes, file_size);
	primes_file.close();
}
void unload_primes()
{
	free(primes);
}



struct WeightedTone
{
	int16_t pitch;
	uint32_t weight;
};



int main(int argc, char **argv)
{
	// Seeding
	uint64_t seed;
	{
		seed = 0;
		std::cout << "Enter seed (uint64); 0 for auto: " << std::flush;
		std::cin >> seed;
		if(seed)
			u32_srand(seed);
		else {
			seed = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
			seed = (((seed << 2) & 0x0'ff'ff'ff'fc) << 32) | (seed >> 30 << 2);
			std::cout << "Seed: " << seed << std::endl;
			u32_srand(seed);
		}
	}

	// Setting the pitch range
	int16_t pitch_min, pitch_max; // inclusive, exclusive
	uint16_t pitch_range;
	{
		std::cout << "Enter pitch range (uint16): " << std::flush;
		std::cin >> pitch_range;
		if(pitch_range < 2) {
			std::cerr << "Pitch range must be at least 2.\n";
			throw std::runtime_error("Pitch range must be at least 2.");
		}
		pitch_min = -((int16_t) (pitch_range / 2));
		pitch_max = (pitch_range / 2) + (pitch_range & 1);
	}

	//load_primes();
	harmony::load_dissonances();

	// Old instrument generator, MIDI is the way to go; generates a sampled version of an instrument, that is then pitch-shifted when add_tone is called.
	uint16_t instrument_count = 1;
	int16_t *instruments = (int16_t*) malloc(instrument_count * 1024 * sizeof(int16_t)); // 1024 samples per instrument
	for(uint16_t instrument_i = 0; instrument_i < instrument_count; instrument_i++) {
		for(uint16_t i = 0; i < 1024; i++)
			instruments[1024 * instrument_i + i] = (int16_t) (sin(i * 2 * M_PI / 1024) * INT16_MAX / 8);
		for(uint8_t freq_i = 2; freq_i < 16; freq_i++) {
			uint16_t volume = roughly_gauss_0();
			volume >>= freq_i;
			uint16_t shift = u32_rand();
			for(uint16_t i = 0; i < 1024; i++)
				instruments[instrument_i * 1024 + i] += (int16_t) (sin((i + shift) * freq_i * 2 * M_PI / 1024) * volume);
		}
	}


	int structure_tree_depth;
	std::cout << "Enter structure tree depth: ";
	std::cin >> structure_tree_depth;


	int structure_cutoff;
	std::cout << "Enter structure cutoff for harmony setup: ";
	std::cin >> structure_cutoff;


	uint16_t structure_size;
	structure::Group *structure = structure::forward_tree(0, structure_tree_depth, &structure_size);
	uint16_t structure_unit_count = structure[0].unit_count;

	int level = structure_tree_depth;
	for(int i = 0; i < structure_size; i++) {
		for(; level > (structure[i].level+1); level--)
			std::cout << "| ";
		std::cout << "--";
		level--;
		if(level == 0) {
			std::cout << '\n';
			level = structure_tree_depth;
			for(int index = 0; index < structure[i].subgroup_count-1; index++) {
				for(int j = 0; j < structure_tree_depth; j++)
					std::cout << "| ";
				std::cout << '\n';
			}
		}
	}
	for(int i = 0; i < structure_tree_depth; i++)
		std::cout << "--";
	std::cout << '\n';

	std::cout << "\n<div class=\"tree\">";
	for(int i = 0; i < structure_size; i++) {
		if(i && (!structure[i-1].level))
			for(int index = 0; index <= structure[i].level; index++)
				std::cout << "</div>";
		std::cout << "<div class=\"branch\">";
		if(!structure[i].level)
			for(int index = 0; index < structure[i].subgroup_count; index++)
				std::cout << "<div class=\"unit\"></div>";
	}
	for(int index = 0; index < structure_tree_depth; index++)
		std::cout << "</div>";
	std::cout << "</div>\n\n";

	std::cout << "Structure size: " << structure_size << "\nBeat count: " << structure_unit_count << '\n';

	uint16_t harmony_count;
	uint32_t link_count;
	harmony::Link *links = structure::setup_harmony(structure_size, structure_tree_depth, structure, structure_cutoff, 2'500'000'000, UINT32_MAX, &harmony_count, &link_count);
	for(int i = 0; i < link_count; i++)
		std::cout << "- " << links[i].a << '\t' << links[i].b << "\t: " << links[i].target_relation << '\n';



	// Harmony diffuse test
	uint32_t *weights = harmony::generate_harmonies(harmony_count, pitch_range, 400'000'000, 20'000, link_count, links, NULL, NULL, false, false);


	/*for(uint16_t harmony_i = 0; harmony_i < harmony_count; harmony_i++) {
		uint32_t *curr_weights = weights + ((uint32_t) harmony_i * pitch_range);
		for(uint16_t i = 0; i < pitch_range; i++) {
			std::cout << i << '\t';
			for(int index = 0; index < (curr_weights[i] >> 22); index++) {
				if(!(index & 0x3f))
					std::cout << '|';
				else if(!(index & 0xf))
					std::cout << ' ';
				else if(!(index & 3))
					std::cout << '-';
				std::cout << '#';
			}
			std::cout << '\n';
		}
		std::cout << "--------\n";
	}*/


	std::cout << "----Relations----\n";
	for(uint16_t i = 0; i < link_count; i++)
		std::cout << links[i].a << '\t' << links[i].b << '\t' << harmony::evaluate_relation(pitch_range, weights + ((uint32_t) pitch_range * links[i].a), weights + ((uint32_t) pitch_range * links[i].b)) << '\n';

	std::cout << "----Complexities----\n";
	for(uint16_t i = 0; i < harmony_count; i++)
		std::cout << i << '\t' << harmony::evaluate_complexity(pitch_range, weights + ((uint32_t) pitch_range * i)) << '\n';


	WeightedTone *weighted_tones = (WeightedTone*) malloc((uint32_t) pitch_range * harmony_count * sizeof(WeightedTone));
	uint16_t *accepted_tones = (uint16_t*) malloc(harmony_count * sizeof(uint16_t));
	uint32_t total_accepted_tones = 0;
	for(uint16_t harmony_i = 0; harmony_i < harmony_count; harmony_i++) {
		uint32_t *curr_weights = weights + ((uint32_t) harmony_i * pitch_range);
		WeightedTone *curr_w_tones = weighted_tones + ((uint32_t) harmony_i * pitch_range);
		for(uint16_t i = 0; i < pitch_range; i++)
			curr_w_tones[i] = {(int16_t) (i + pitch_min), curr_weights[i]};
		std::sort(curr_w_tones, curr_w_tones + pitch_range, [=](WeightedTone a, WeightedTone b){return a.weight > b.weight;});
		const uint32_t target_weight = 0x80'00'00'00;
		uint32_t cum_weight = 0;
		for(accepted_tones[harmony_i] = 0; (cum_weight < target_weight) && (accepted_tones[harmony_i] < pitch_range); accepted_tones[harmony_i]++)
			cum_weight += curr_w_tones[accepted_tones[harmony_i]].weight;
		total_accepted_tones += accepted_tones[harmony_i];
		std::sort(curr_w_tones, curr_w_tones + accepted_tones[harmony_i], [=](WeightedTone a, WeightedTone b){return a.pitch < b.pitch;});
	}

	std::cout << "WAAAA" << std::endl;

	int16_t *samples = (int16_t*) malloc((structure_unit_count*2) * TIME_UNIT * sizeof(int16_t));
	for(int i = 0; i < (TIME_UNIT * structure_unit_count); i++)
		samples[i] = 0;
	uint16_t write_i = 0;
	uint16_t group_i = 0;
	for(uint16_t harmony_i = 0; harmony_i < harmony_count; harmony_i++) {
		WeightedTone *curr_w_tones = weighted_tones + ((uint32_t) harmony_i * pitch_range);
		/*for(int i = 0; i < accepted_tones[harmony_i]; i++) {
			add_tone(curr_w_tones[i].pitch, write_i * TIME_UNIT, (write_i + 1) * TIME_UNIT, 0x80'00, 0, instruments, samples);
			write_i++;
		}*/
		if(structure_cutoff)
			while(structure[group_i].level != (structure_cutoff-1))
				group_i++;
		for(int i = 0; i < accepted_tones[harmony_i]; i++)
			add_tone(curr_w_tones[i].pitch, write_i * TIME_UNIT, (write_i + (structure_cutoff ? structure[group_i].unit_count : 1)) * TIME_UNIT, 0x20'00, 0, instruments, samples);
		if(structure_cutoff)
			write_i += structure[group_i++].unit_count;
		else {
			write_i++; group_i++;
		}
	}

	std::cout << "RAAAA" << std::endl;

	/*// Prefix sums
	for(int i = 1; i < pitch_range; i++)
		weights[i] += weights[i-1];
	weights[pitch_range-1] = 0xff'ff'ff'ff; // Sneaky fix
	for(int i = 0; i < 16; i++) {
		uint32_t count = roughly_gauss_0() >> 29;
		for(int index = 0; index < count; index++) {
			int16_t pitch = (int16_t) (std::lower_bound(weights, weights + pitch_range, u32_rand()) - weights) + pitch_min;
			uint32_t start = i;
			uint32_t end = start + (u32_rand() >> 30);
			add_tone(pitch, (start + accepted_tones + 4) * TIME_UNIT, (end + accepted_tones + 5) * TIME_UNIT, 0x20'00, 0, instruments, samples);
		}
	}*/

/*
	uint32_t treshold = 3 << 27;

	int tone_count = 0;
	for(int i = 0; i < 64; i++)
		if(weights[i] > treshold)
			tone_count++;
	int16_t *samples = (int16_t*) malloc((tone_count+1) * TIME_UNIT * sizeof(int16_t));
	for(int i = 0; i < (TIME_UNIT * tone_count); i++)
		samples[i] = 0;
	int tone_i = 0;
	for(int i = 0; i < 48; i++)
		if(weights[i] > treshold) {
			add_tone(i - 24, tone_i * TIME_UNIT, (tone_i+1) * TIME_UNIT, 0x80'00, 0, instruments, samples);
			tone_i++;
		}
	for(int i = 0; i < 48; i++)
		if(weights[i] > treshold)
			add_tone(i - 24, tone_count * TIME_UNIT, (tone_count+1) * TIME_UNIT, 0x20'00, 0, instruments, samples);
			*/


	std::ofstream wav_file("sample.wav");
	WavHeader header(structure_unit_count);
	wav_file.write((char*) &header, sizeof(WavHeader));
	wav_file.write((char*) samples, structure_unit_count * TIME_UNIT * sizeof(int16_t));
	wav_file.close();

	//unload_primes();
	harmony::unload_dissonances();

	return 0;
}
