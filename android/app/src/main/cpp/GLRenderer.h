// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#pragma once

#include <GLES3/gl3.h>
#include <cstdint>
#include <mutex>
#include <vector>

class AndroidDraw;

struct ShaderParams
{
	int filterId = 2;             // Default: Super-xBR high-res filter
	int aspectMode = 0;           // 0=4:3, 1=1:1 pixel, 2=Integer, 3=Stretch
	float scanlineStrength = 0.0f;
	float vignetteStrength = 0.0f;
	float aberrationPx = 0.0f;
	float curvatureAmount = 0.0f;
	float sharpness = 0.65f;
	float maskStrength = 0.0f;
	bool smoothstepEnabled = true;
	float scanlineNativeHeight = 0.0f; // <= 0 means auto (texH)
};

class GLRenderer
{
public:
	enum FilterId
	{
		FILTER_NEAREST = 0,
		FILTER_SHARP_BILINEAR = 1,
		FILTER_SUPER_XBR = 2,
		FILTER_XBR_LV2 = 3,
		FILTER_SCALE2X = 4,
		FILTER_JINC2_SHARPER = 5,
		FILTER_CRT_GAMMA = 6,
		FILTER_CRT_LOTTES = 7,
		FILTER_CRT_EASYMODE = 8,
		FILTER_LCD_GRID = 9,
		FILTER_COUNT
	};

	GLRenderer();
	~GLRenderer();

	void OnSurfaceCreated();
	void OnSurfaceChanged(int width, int height);
	void OnDrawFrame(AndroidDraw* drawDev);

	void SetParams(const ShaderParams& params);
	ShaderParams GetParams() const;

private:
	void DestroyGLObjects();
	bool CreateResources();
	void EnsureTextureSizes(int w, int h);
	static GLuint CompileShader(GLenum type, const char* src);
	static GLuint LinkProgram(const char* vsSrc, const char* fsSrc);
	static void CreateFBO(int w, int h, GLint filter, GLuint& fbo, GLuint& tex);

	void ComputeViewport(int& vx, int& vy, int& vw, int& vh) const;

	mutable std::mutex paramMutex;
	ShaderParams params;

	int surfaceW;
	int surfaceH;
	int texW;
	int texH;
	uint64_t lastUploadedSeq;

	std::vector<uint8_t> uploadRgba;

	GLuint dummyVao;
	GLuint texBase;

	GLuint fboUpscale1;
	GLuint texUpscale1;
	GLuint fboUpscale2;
	GLuint texUpscale2;

	GLuint progSuperXbr1;
	GLuint progSuperXbr2;
	GLuint progScale2x;
	GLuint progDisplay[FILTER_COUNT];
};
