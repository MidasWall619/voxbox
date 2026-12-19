// RSP-550 System Exclusive: the unit's address map (Owner's Manual pp. 49-66).
//
// Roland ID 41H, Model ID 38H, Device ID = MIDI channel - 1. DT1 (12H) carries
// data, RQ1 (11H) requests it. Addresses are 3 bytes:
//   02 00 00  temporary (edit buffer)
//   03 nn 00  internal memory 1-128   (nn = number - 1)
//   04 nn 00  internal memory 129-160 (nn = number - 129)
// Each program block is 61H bytes: name (00-0F), 00 (10), algorithm code (11),
// bypass/block bits (12-13), parameters 1-50 (14-45), Control Assign (46-5F),
// end of data (60). Values of 128 or more use two slots, LSB first.
#pragma once

#include "Engine.h"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace rsp::sysex {

constexpr uint8_t kRoland = 0x41, kModel = 0x38, kDT1 = 0x12, kRQ1 = 0x11;
constexpr int kBlockSize = 0x61;
using Block = std::array<uint8_t, kBlockSize>;
using Bytes = std::vector<uint8_t>;

// ---- Generated tables (SysexMap.cpp) ----
struct ParamSlot { int par; const char* id; bool pair; int offset; };  // SysEx value = engine value + offset
struct BitSlot { int byte; int bit; const char* id; };                  // block on/off bits
struct AlgoMap
{
    int number;                       // 161..199
    int code;                         // value stored at offset 11H
    std::vector<ParamSlot> params;
    std::vector<BitSlot> bits;
    std::vector<const char*> ext;     // Control Assign target table (nA): engine id, "@bypass" or "@pitch:<id>"
    std::vector<const char*> unmapped;
};
const std::vector<AlgoMap>& algoMaps();
const AlgoMap* mapForNumber (int number);
const AlgoMap* mapForCode (int code);

// ---- Program blocks ----
Block encodeProgram (const Program& p);
// Returns false (and leaves p untouched) when the block is not a valid program.
bool decodeProgram (const Block& b, Program& p, std::string* error = nullptr);

// ---- Messages ----
uint8_t checksum (const uint8_t* data, size_t n);
Bytes makeDT1 (int deviceId, uint32_t address, const uint8_t* data, size_t n);
Bytes makeRQ1 (int deviceId, uint32_t address, uint32_t size);
uint32_t programAddress (int number);   // 0 = temporary area
Bytes programMessage (int deviceId, int number, const Program& p);

// Everything in user memory (1-160) as one .syx stream, plus the edit buffer when given.
Bytes exportBank (const Engine& e, int deviceId, const Program* editBuffer = nullptr);

// Requests for a bulk dump from the unit: one RQ1 per program block.
std::vector<Bytes> requestAll (int deviceId);

// Collects DT1 messages (from a file or live MIDI) into program blocks. A block
// is decoded once all its bytes 00H-60H have arrived, in any number of packets.
class Receiver
{
public:
    struct Result { int number; Program program; };   // number 0 = temporary area
    // Feed one complete message F0 .. F7. Returns the programs it completed.
    std::vector<Result> feed (const uint8_t* msg, size_t n);
    // Feed a whole .syx file (any number of messages).
    std::vector<Result> feedStream (const uint8_t* data, size_t n);
    int badChecksums = 0, ignored = 0;
    std::vector<std::string> errors;

private:
    struct Pending { Block data {}; std::array<bool, kBlockSize> have {}; };
    std::array<Pending, 161> blocks;   // 0 = temporary, 1-160 = memory
};

} // namespace rsp::sysex
