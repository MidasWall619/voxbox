// Internal factory hooks for each family of algorithms.
#pragma once
#include "Algorithm.h"

namespace rsp {
std::unique_ptr<Algorithm> makeReverbAlgorithm (int n);   // 161-171
std::unique_ptr<Algorithm> makeDelayAlgorithm (int n);    // 172-176
std::unique_ptr<Algorithm> makeModAlgorithm (int n);      // 177-182, 186-191
std::unique_ptr<Algorithm> makePitchAlgorithm (int n);    // 183-185
std::unique_ptr<Algorithm> makeVocoderAlgorithm (int n);  // 192
std::unique_ptr<Algorithm> makeMultiAlgorithm (int n);    // 193-199
} // namespace rsp
