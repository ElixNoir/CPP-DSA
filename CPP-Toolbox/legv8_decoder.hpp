#pragma once

#include <bit>
#include <cstdint>
#include <limits>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace LEGv8 {

	enum class Format : uint8_t {

		UNKNOWN,
		R,
		I,
		D,
		B,
		CB,
		IM,
		IW

	};

	struct DecodedInstruction {

		Format format = Format::UNKNOWN;

		//uint8_t opcode = 0;

		uint8_t condition = 0;
		uint8_t rd = 0;
		uint8_t rn = 0;
		uint8_t rm = 0;
		uint8_t rt = 0;

		uint16_t shamt = 0;

		int64_t immediate = 0;

	};

	constexpr int64_t sign_extend(uint32_t value, unsigned bits) noexcept {
		const uint32_t sign = uint32_t(1) << (bits - 1);
		return static_cast<int64_t>(value ^ sign) - static_cast<int64_t>(sign);
	}

	constexpr int64_t decode_branch(uint32_t instruction) noexcept {
		const uint32_t op6 = instruction >> 26;
		const uint32_t op8 = instruction >> 24;

		// B (000101) and BL (100101) - 26-bit immediate
		if (op6 == 0b000101 || op6 == 0b100101)
			return sign_extend(instruction & 0x03FFFFFF, 26) * 4;

		// B.cond (01010100, bit 4 == 0), CBZ (10110100), CBNZ (10110101) - 19-bit immediate
		if ((op8 == 0b01010100 && (instruction & 0x10) == 0) || op8 == 0b10110100 || op8 == 0b10110101)
			return sign_extend((instruction >> 5) & 0x7FFFF, 19) * 4;

		return std::numeric_limits<int64_t>::min();
	}

	constexpr DecodedInstruction decode(uint32_t instruction) noexcept {
		DecodedInstruction result{};

		if ((instruction >> 21 & 0x7FF) == 0x458) {
			result.format = Format::R;
			result.rm = (instruction >> 16) & 0x1F;
			result.shamt = (instruction >> 10) & 0x3F;
			result.rn = (instruction >> 5) & 0x1F;
			result.rd = instruction & 0x1F;
			return result;
		}

		if ((instruction >> 22 & 0x3FF) == 0x244) {
			result.format = Format::I;
			result.immediate = sign_extend((instruction >> 10) & 0xFFF, 12);
			result.rn = (instruction >> 5) & 0x1F;
			result.rd = instruction & 0x1F;
			return result;
		}

		if ((instruction >> 21 & 0x7FF) == 0x7C2) {
			result.format = Format::D;
			result.immediate = sign_extend((instruction >> 12) & 0x1FF, 9);
			result.rn = (instruction >> 5) & 0x1F;
			result.rt = instruction & 0x1F;
			return result;
		}

		if ((instruction >> 26) == 0b000101) {
			result.format = Format::B;
			result.immediate = sign_extend(instruction & 0x03FFFFFF, 26) << 2;
			return result;
		}

		if ((instruction >> 24) == 0b01010100) {
			result.format = Format::CB;
			result.immediate = sign_extend((instruction >> 5) & 0x7FFFF, 19) << 2;
			result.rt = instruction & 0x1F;
			result.condition = instruction & 0xF;
			return result;
		}

		return result;
	}

	inline int legv8_program() {
#pragma region Read instructions into memory
	std::vector<uint32_t> instructions;

	std::ifstream file("program.bin", std::ios::binary);
	if (!file)
		return false;

	file.seekg(0, std::ios::end);
	const auto streamEnd = file.tellg();
	if (streamEnd < 0 || streamEnd % 4 != 0)
		return false;

	const size_t length = static_cast<size_t>(streamEnd) >> 2;
	instructions.resize(length);

	file.seekg(0, std::ios::beg);
	file.read(reinterpret_cast<char*>(instructions.data()), streamEnd);

	if (!(file.good() || file.eof() && file.gcount() == streamEnd)) {
		std::cerr << "Failed to read program.bin\n";
		return 1;
	}

	file.close();
#pragma endregion

#pragma region Identify which instructions are branches and where they point to
	constexpr size_t bitCount = sizeof(uintmax_t) * 8;
	constexpr size_t bitShift = std::bit_width(bitCount - 1);

	std::vector<uintmax_t> bitset;
	bitset.resize((length + bitCount - 1) >> bitShift);

	for (size_t programCounter = 0; programCounter < length; ++programCounter) {
		const uint32_t instruction = instructions[programCounter];
		const auto immediate = LEGv8::decode_branch(instruction);
		if (immediate == std::numeric_limits<int64_t>::min())
			continue;

		const int64_t target = static_cast<int64_t>(programCounter << 2) + immediate;
		if (target < 0 || target >= static_cast<int64_t>(length << 2) || target & 3)
			continue;

		const size_t index = target >> 2;
		bitset[index >> bitShift] |= uintmax_t(1) << (index & (bitCount - 1));
	}
#pragma endregion

#pragma region Iterate and concatenate in output
	size_t index = 0;
	size_t wordIndex = 0;

	uintmax_t pending = bitset.empty() ? 0 : bitset[0];

	while (index < length) {
		while (!pending && ++wordIndex < bitset.size())
			pending = bitset[wordIndex];

		size_t nextLabelIndex = length;

		if (pending) {
			nextLabelIndex = (wordIndex << bitShift) + std::countr_zero(pending);
			pending &= pending - 1;
		}

		for (; index < nextLabelIndex; ++index) {
			const uint32_t instruction = instructions[index];
			// output legv8 instruction string
		}

		if (nextLabelIndex == length)
			break;

		std::cout << 'L' << nextLabelIndex << ":\n";

		const uint32_t instruction = instructions[index];
		// output legv8 instruction string

		++index;
	}
#pragma endregion

	return 0;
}


}