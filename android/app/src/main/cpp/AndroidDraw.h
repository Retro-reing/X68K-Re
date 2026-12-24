// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

class AndroidDraw
{
public:
	AndroidDraw();
	~AndroidDraw() = default;

	void SubmitFrameRgb565(const void* data, int w, int h, size_t pitchBytes);
	void SubmitFrameRgb32(const uint32_t* data, int w, int h, size_t rowPixels, float rScale = 1.0f, float gScale = 1.0f, float bScale = 1.0f);
	void ClearFrame();
	bool CopyLatestFrame(std::vector<uint8_t>& outRgba, int& outW, int& outH, uint64_t& lastSeq);

private:
	std::mutex frameMutex;
	std::vector<uint8_t> rgbaBuffer;
	std::vector<uint8_t> emuWriteBuffer;
	int width;
	int height;
	uint64_t frameSeq;
};
