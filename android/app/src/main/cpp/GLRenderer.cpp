// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#include "GLRenderer.h"
#include "Shaders.h"
#include "AndroidDraw.h"
#include <android/log.h>
#include <algorithm>
#include <cstring>

GLRenderer::GLRenderer()
	: surfaceW(1280), surfaceH(800), texW(768), texH(512), lastUploadedSeq(0),
	  dummyVao(0), texBase(0),
	  fboUpscale1(0), texUpscale1(0),
	  fboUpscale2(0), texUpscale2(0),
	  progSuperXbr1(0), progSuperXbr2(0), progScale2x(0)
{
	uploadRgba.assign(static_cast<size_t>(texW) * texH * 4, 0);
	for (int i = 0; i < FILTER_COUNT; i++)
		progDisplay[i] = 0;
}

GLRenderer::~GLRenderer()
{
	DestroyGLObjects();
}

void GLRenderer::SetParams(const ShaderParams& p)
{
	std::lock_guard<std::mutex> lock(paramMutex);
	params = p;
	if (params.filterId < 0 || params.filterId >= FILTER_COUNT)
		params.filterId = FILTER_NEAREST;
}

ShaderParams GLRenderer::GetParams() const
{
	std::lock_guard<std::mutex> lock(paramMutex);
	return params;
}

GLuint GLRenderer::CompileShader(GLenum type, const char* src)
{
	GLuint sh = glCreateShader(type);
	if (!sh) return 0;
	glShaderSource(sh, 1, &src, nullptr);
	glCompileShader(sh);
	GLint ok = GL_FALSE;
	glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		char logBuf[1024];
		glGetShaderInfoLog(sh, sizeof(logBuf), nullptr, logBuf);
		__android_log_print(ANDROID_LOG_ERROR, "PX68kGL", "Shader compile error: %s", logBuf);
		glDeleteShader(sh);
		return 0;
	}
	return sh;
}

GLuint GLRenderer::LinkProgram(const char* vsSrc, const char* fsSrc)
{
	GLuint vs = CompileShader(GL_VERTEX_SHADER, vsSrc);
	GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fsSrc);
	if (!vs || !fs)
	{
		if (vs) glDeleteShader(vs);
		if (fs) glDeleteShader(fs);
		return 0;
	}

	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);
	glDeleteShader(vs);
	glDeleteShader(fs);

	GLint ok = GL_FALSE;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok)
	{
		char logBuf[1024];
		glGetProgramInfoLog(prog, sizeof(logBuf), nullptr, logBuf);
		__android_log_print(ANDROID_LOG_ERROR, "PX68kGL", "Program link error: %s", logBuf);
		glDeleteProgram(prog);
		return 0;
	}
	return prog;
}

void GLRenderer::CreateFBO(int w, int h, GLint filter, GLuint& fbo, GLuint& tex)
{
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void GLRenderer::DestroyGLObjects()
{
	if (dummyVao) { glDeleteVertexArrays(1, &dummyVao); dummyVao = 0; }
	if (texBase) { glDeleteTextures(1, &texBase); texBase = 0; }

	if (fboUpscale1) { glDeleteFramebuffers(1, &fboUpscale1); fboUpscale1 = 0; }
	if (texUpscale1) { glDeleteTextures(1, &texUpscale1); texUpscale1 = 0; }
	if (fboUpscale2) { glDeleteFramebuffers(1, &fboUpscale2); fboUpscale2 = 0; }
	if (texUpscale2) { glDeleteTextures(1, &texUpscale2); texUpscale2 = 0; }

	if (progSuperXbr1) { glDeleteProgram(progSuperXbr1); progSuperXbr1 = 0; }
	if (progSuperXbr2) { glDeleteProgram(progSuperXbr2); progSuperXbr2 = 0; }
	if (progScale2x) { glDeleteProgram(progScale2x); progScale2x = 0; }
	for (int i = 0; i < FILTER_COUNT; i++)
	{
		if (progDisplay[i]) { glDeleteProgram(progDisplay[i]); progDisplay[i] = 0; }
	}
}

void GLRenderer::EnsureTextureSizes(int w, int h)
{
	if (w <= 0 || h <= 0) return;
	if (w == texW && h == texH && texBase != 0) return;

	texW = w;
	texH = h;

	if (texBase) { glDeleteTextures(1, &texBase); texBase = 0; }
	if (fboUpscale1) { glDeleteFramebuffers(1, &fboUpscale1); fboUpscale1 = 0; }
	if (texUpscale1) { glDeleteTextures(1, &texUpscale1); texUpscale1 = 0; }
	if (fboUpscale2) { glDeleteFramebuffers(1, &fboUpscale2); fboUpscale2 = 0; }
	if (texUpscale2) { glDeleteTextures(1, &texUpscale2); texUpscale2 = 0; }

	glGenTextures(1, &texBase);
	glBindTexture(GL_TEXTURE_2D, texBase);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, texW, texH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	CreateFBO(texW * 2, texH * 2, GL_NEAREST, fboUpscale1, texUpscale1);
	CreateFBO(texW * 2, texH * 2, GL_LINEAR,  fboUpscale2, texUpscale2);
}

bool GLRenderer::CreateResources()
{
	DestroyGLObjects();
	lastUploadedSeq = 0;

	glGenVertexArrays(1, &dummyVao);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	int initW = texW > 0 ? texW : 768;
	int initH = texH > 0 ? texH : 512;
	texW = 0;
	texH = 0;
	EnsureTextureSizes(initW, initH);

	progSuperXbr1 = LinkProgram(PX68kShaders::kCommonVS, PX68kShaders::kSuperXbrPass1FS);
	progSuperXbr2 = LinkProgram(PX68kShaders::kCommonVS, PX68kShaders::kSuperXbrPass2FS);
	progScale2x   = LinkProgram(PX68kShaders::kCommonVS, PX68kShaders::kScale2xFS);

	progDisplay[FILTER_NEAREST]        = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kNearestFS);
	progDisplay[FILTER_SHARP_BILINEAR] = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kSharpBilinearFS);
	progDisplay[FILTER_SUPER_XBR]      = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kSharpBilinearFS);
	progDisplay[FILTER_XBR_LV2]        = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kXbrLv2FS);
	progDisplay[FILTER_SCALE2X]        = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kSharpBilinearFS);
	progDisplay[FILTER_JINC2_SHARPER]  = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kJinc2SharperFS);
	progDisplay[FILTER_CRT_GAMMA]      = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kCrtGammaFS);
	progDisplay[FILTER_CRT_LOTTES]     = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kCrtLottesFS);
	progDisplay[FILTER_CRT_EASYMODE]   = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kCrtEasymodeFS);
	progDisplay[FILTER_LCD_GRID]       = LinkProgram(PX68kShaders::kFlipVS, PX68kShaders::kLcdGridFS);

	return progDisplay[FILTER_NEAREST] != 0;
}

void GLRenderer::OnSurfaceCreated()
{
	CreateResources();
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
}

void GLRenderer::OnSurfaceChanged(int width, int height)
{
	surfaceW = std::max(1, width);
	surfaceH = std::max(1, height);
}

void GLRenderer::ComputeViewport(int& vx, int& vy, int& vw, int& vh) const
{
	ShaderParams p = GetParams();
	if (p.aspectMode == 3)
	{
		vx = 0; vy = 0; vw = surfaceW; vh = surfaceH;
		return;
	}

	if (p.aspectMode == 2)
	{
		int baseW = std::max(1, texW);
		int baseH = std::max(1, texH);
		int scale = std::min(surfaceW / baseW, surfaceH / baseH);
		if (scale >= 1)
		{
			vw = baseW * scale;
			vh = baseH * scale;
		}
		else
		{
			vw = std::min(surfaceW, baseW);
			vh = std::min(surfaceH, baseH);
		}
		vx = (surfaceW - vw) / 2;
		vy = (surfaceH - vh) / 2;
		return;
	}

	float targetAspect = (p.aspectMode == 1)
		? (16.0f / 9.0f)
		: (4.0f / 3.0f);
	float screenAspect = static_cast<float>(surfaceW) / static_cast<float>(surfaceH);

	if (screenAspect > targetAspect)
	{
		vh = surfaceH;
		vw = static_cast<int>(surfaceH * targetAspect + 0.5f);
	}
	else
	{
		vw = surfaceW;
		vh = static_cast<int>(surfaceW / targetAspect + 0.5f);
	}
	vx = (surfaceW - vw) / 2;
	vy = (surfaceH - vh) / 2;
}

void GLRenderer::OnDrawFrame(AndroidDraw* drawDev)
{
	if (!dummyVao || !progDisplay[FILTER_NEAREST])
		return;

	glBindVertexArray(dummyVao);

	int newW = texW;
	int newH = texH;
	if (drawDev && drawDev->CopyLatestFrame(uploadRgba, newW, newH, lastUploadedSeq))
	{
		EnsureTextureSizes(newW, newH);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texBase);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, texW, texH, GL_RGBA, GL_UNSIGNED_BYTE, uploadRgba.data());
	}

	ShaderParams p = GetParams();
	GLuint presentTex = texBase;
	float srcW = static_cast<float>(texW);
	float srcH = static_cast<float>(texH);

	if (p.filterId == FILTER_SUPER_XBR && progSuperXbr1 && progSuperXbr2 && texW <= 1024 && texH <= 1024)
	{
		int upW = texW * 2;
		int upH = texH * 2;

		glBindFramebuffer(GL_FRAMEBUFFER, fboUpscale1);
		glViewport(0, 0, upW, upH);
		glUseProgram(progSuperXbr1);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texBase);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glUniform1i(glGetUniformLocation(progSuperXbr1, "uSrcTex"), 0);
		glUniform2f(glGetUniformLocation(progSuperXbr1, "uSourceSize"), srcW, srcH);
		glUniform2f(glGetUniformLocation(progSuperXbr1, "uSourceSizeInv"), 1.0f / srcW, 1.0f / srcH);
		glUniform1f(glGetUniformLocation(progSuperXbr1, "uSharpness"), p.sharpness);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		glBindFramebuffer(GL_FRAMEBUFFER, fboUpscale2);
		glViewport(0, 0, upW, upH);
		glUseProgram(progSuperXbr2);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texUpscale1);
		glUniform1i(glGetUniformLocation(progSuperXbr2, "uSrcTex"), 0);
		glUniform2f(glGetUniformLocation(progSuperXbr2, "uSourceSizeInv"), 1.0f / static_cast<float>(upW), 1.0f / static_cast<float>(upH));
		glUniform1f(glGetUniformLocation(progSuperXbr2, "uSharpness"), p.sharpness);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		presentTex = texUpscale2;
		srcW = static_cast<float>(upW);
		srcH = static_cast<float>(upH);
	}
	else if (p.filterId == FILTER_SCALE2X && progScale2x && texW <= 1024 && texH <= 1024)
	{
		int upW = texW * 2;
		int upH = texH * 2;

		glBindFramebuffer(GL_FRAMEBUFFER, fboUpscale2);
		glViewport(0, 0, upW, upH);
		glUseProgram(progScale2x);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texBase);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glUniform1i(glGetUniformLocation(progScale2x, "uSrcTex"), 0);
		glUniform2f(glGetUniformLocation(progScale2x, "uSourceSize"), srcW, srcH);
		glUniform2f(glGetUniformLocation(progScale2x, "uSourceSizeInv"), 1.0f / srcW, 1.0f / srcH);
		glDrawArrays(GL_TRIANGLES, 0, 3);

		presentTex = texUpscale2;
		srcW = static_cast<float>(upW);
		srcH = static_cast<float>(upH);
	}

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, surfaceW, surfaceH);
	glClearColor(0.02f, 0.02f, 0.03f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	int vx, vy, vw, vh;
	ComputeViewport(vx, vy, vw, vh);
	glViewport(vx, vy, vw, vh);

	GLuint prog = progDisplay[p.filterId];
	if (!prog) prog = progDisplay[FILTER_NEAREST];

	glUseProgram(prog);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, presentTex);

	bool useLinear = (p.filterId == FILTER_SHARP_BILINEAR ||
	                  p.filterId == FILTER_SUPER_XBR ||
	                  p.filterId == FILTER_SCALE2X);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, useLinear ? GL_LINEAR : GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, useLinear ? GL_LINEAR : GL_NEAREST);

	float effectiveScanlineHeight = (p.scanlineNativeHeight > 1.0f)
		? p.scanlineNativeHeight
		: static_cast<float>(std::max(1, texH));

	glUniform1i(glGetUniformLocation(prog, "uSrcTex"), 0);
	glUniform2f(glGetUniformLocation(prog, "uSourceSize"), srcW, srcH);
	glUniform2f(glGetUniformLocation(prog, "uSourceSizeInv"), 1.0f / srcW, 1.0f / srcH);
	glUniform2f(glGetUniformLocation(prog, "uOutputSize"), static_cast<float>(vw), static_cast<float>(vh));
	glUniform1f(glGetUniformLocation(prog, "uScanlineStrength"), p.scanlineStrength);
	glUniform1f(glGetUniformLocation(prog, "uVignetteStrength"), p.vignetteStrength);
	glUniform1f(glGetUniformLocation(prog, "uAberrationPx"), p.aberrationPx);
	glUniform1f(glGetUniformLocation(prog, "uCurvatureAmount"), p.curvatureAmount);
	glUniform1f(glGetUniformLocation(prog, "uSharpness"), p.sharpness);
	glUniform1f(glGetUniformLocation(prog, "uMaskStrength"), p.maskStrength);
	glUniform1f(glGetUniformLocation(prog, "uSmoothstepEnabled"), p.smoothstepEnabled ? 1.0f : 0.0f);
	glUniform1f(glGetUniformLocation(prog, "uScanlineNativeHeight"), effectiveScanlineHeight);

	glDrawArrays(GL_TRIANGLES, 0, 3);
	glBindVertexArray(0);
}
