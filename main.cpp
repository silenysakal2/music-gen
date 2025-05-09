#include <iostream>
#include <fstream>
#include <vector>
#include <cstring>
#include <cstdint>
#define _USE_MATH_DEFINES
#include <cmath>
#include <chrono>

#define SAMPLERATE 0x1'00'00
#define BASE_TONE 440.0
#define TIME_UNIT 20160 // Should be well divisible
// 20160 = 2^6 * 3^2 * 5 * 7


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


struct StructureGroup // Meant to have a bunch of these in an array; that's why it has a fixed length, and indices instead of pointers
{
	uint16_t parent;
	uint16_t end;
	uint16_t length; // in TIME_UNITs
};

struct StructureLevel
{
	uint16_t group;
	uint8_t prime_factor;
	uint16_t expected_length;
	uint16_t reference; // UINT_MAX for none
	uint32_t ref_weight; // Stands for reference weight
};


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
		memcpy(this->RIFF, "RIFF", 4); // To avoid the zero at the end of cstring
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

int main(int argc, char **argv)
{
	// Seed
	uint64_t seed;
	{
		seed = 0;
		std::cout << "Enter seed (uint64); 0 for auto: " << std::flush;
		std::cin >> seed;
		if(seed)
			u32_srand(seed);
		else {
			seed = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
			std::cout << "Seed: " << seed << std::endl;
			u32_srand(seed);
		}
	}

	// Load the primes
	uint32_t *primes;
	{
		std::ifstream primes_file("primes16777216_uint32.bin", std::ios::binary | std::ios::ate);
		size_t file_size = primes_file.tellg();
		primes = (uint32_t*) malloc(file_size);
		primes_file.seekg(0, std::ios::beg);
		primes_file.read((char*) primes, file_size);
		primes_file.close();
	}

	// Generator setup
	uint32_t structure_complexity = 0x2'00'00;
	uint8_t structure_stack_height = 256; // In TIME_UNITs

	/*uint16_t instrument_count;
	std::cout << "Enter instrument count: " << std::flush;
	std::cin >> instrument_count;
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
	}*/

	// Generating the structure using prime stack forward (O(n log n))
	StructureGroup *structure;
	{
		std::vector<StructureGroup> structure_org;
		structure_org.resize(structure_stack_height);
		StructureLevel *structure_stack = (StructureLevel*) malloc(structure_stack_height * sizeof(StructureLevel));
		uint16_t stack_expected_length = 1;
		for(uint8_t i = 0; i < structure_stack_height; i++) {
			uint8_t factor = primes[((uint64_t) roughly_gauss_0() * i) >> 31];
			stack_expected_length *= factor;
			//                    group,                          prime_factor, expected_length,       reference, ref_weight is irrelevant
			structure_stack[i] = {structure_stack_height - i - 1, factor,       stack_expected_length, UINT16_MAX};
		}
		uint8_t structure_stack_pos = 0;
		while(true) { // TODO RELPACE THIS WITH A PROPER STOP CONDITION
		}
	}

	/*int16_t *samples = (int16_t*) malloc(TIME_UNIT * instrument_count * sizeof(int16_t));
	for(uint32_t i = 0; i < TIME_UNIT * instrument_count; i++)
		samples[i] = 0;

	WavHeader file_header(instrument_count);
	std::ofstream sound_file("sample.wav", std::ios::binary);
	sound_file.write((char*) &file_header, sizeof(WavHeader));
	sound_file.write((char*) samples, file_header.data_size);
	sound_file << std::flush;
	sound_file.close();*/

	return 0;
}
