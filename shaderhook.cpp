#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include "minhook/include/MinHook.h"
extern "C" {
#include "utils/num2ascii.h"
}

#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif

typedef PROC (WINAPI *proto_wglGetProcAddress)(LPCSTR);
typedef void (APIENTRY *proto_glShaderSource)(GLuint, GLsizei, const char* const*, const GLint*);
typedef GLuint (APIENTRY *proto_glCreateShader)(GLenum);
typedef void (APIENTRY *proto_glAttachShader)(GLuint, GLuint);
typedef void (APIENTRY *proto_glCompileShader)(GLuint);
typedef void (APIENTRY *proto_glLinkProgram)(GLuint);

proto_wglGetProcAddress g_origWglGetProcAddress = nullptr;
proto_glShaderSource g_origGlShaderSource = nullptr;
proto_glCreateShader g_origGlCreateShader = nullptr;
proto_glAttachShader g_origGlAttachShader = nullptr;
proto_glCompileShader g_origGlCompileShader = nullptr;
proto_glLinkProgram g_origGlLinkProgram = nullptr;

static const int kMaxGlIds = 4096;
static unsigned char g_shaderType[kMaxGlIds];
static bool g_shaderPlayerV[kMaxGlIds];
static GLuint g_programFragment[kMaxGlIds];
static bool g_programPlayer[kMaxGlIds];

static char g_fragmentSrc[kMaxGlIds][65536];
static char g_patchedSrc[70000];

void memoryset(char* dst, int val, int len) 
{
	if (len <= 0) { return; }

	while(len > 0)
	{
		*dst = val;
		dst++;
		len--;
	}
}

int strcomp(const char* first, const char* second) 
{
	while ((*first++) && (second++)) {
	    if (*first != *second) { return 1; }
	}
	return 0;
}

void strncopy(char* dst, const char* src, int i) 
{
	if (i <= 0) { return; }
    while (i--) { *dst++ = *src++; };
}

int strlength(const char *str) {
    int len = 0;
    while (*str++) {
        len++;
    }
    return len;
}

int findstr(const char *str, const char *trg) {
    int mlen = 0;
    int i = 0;
    while (*str) {
        if (*str == trg[mlen]) {
            mlen++;
            if ((!trg[mlen])) {
                return i;
            }
        }
        else {
            if (mlen != 0) {
                i += mlen;
                mlen = 0;
            }
            i++;
        }
        str++;
    }
    return 0;
}

int appendbytes(char *dst, uint64_t cap, uint64_t *pos, const char *src, uint64_t n) {
    uint64_t i = 0;
    while (i < n && *pos + 1 < cap) {
        dst[(*pos)++] = src[i++];
    }
    dst[*pos] = '\0';
    return i == n;
}

void GatherSource(GLsizei count, const char* const* src, const GLint* len, char* out, size_t cap, size_t* outLen) {
    if (!out || cap == 0) return;
    size_t total = 0;
    out[0] = '\0';
    if (!src) {
        *outLen = 0;
        return;
    }
    for (GLsizei i = 0; i < count; ++i) {
        if (!src[i]) continue;
        size_t n = (len && len[i] > 0) ? static_cast<size_t>(len[i]) : strlength(src[i]);
        for (size_t j = 0; j < n && total + 1 < cap; ++j) {
            out[total++] = src[i][j];
        }
    }
    out[total] = '\0';
    if (outLen) *outLen = total;
}

/* SHADER PATCHES */

static const char* buildPlayerFrag(GLuint frag) {
	memoryset(g_patchedSrc, 0, 70000);
    const char* src = g_fragmentSrc[frag];
    int mainPos = findstr(src, "void main");

    uint64_t out = 0;
    int ok = true;
    appendbytes(g_patchedSrc, sizeof(g_patchedSrc), &out, src, static_cast<size_t>(mainPos)) && ok;
    ok = appendbytes(g_patchedSrc, sizeof(g_patchedSrc), &out, "void playerOrigMain", strlength("void playerOrigMain")) && ok;
    ok = appendbytes(g_patchedSrc, sizeof(g_patchedSrc), &out, src + mainPos + strlength("void main"), strlength(src) - static_cast<size_t>(mainPos) - strlength("void main")) && ok;

    if (!findstr(src, "uniform bool isAnimated")) {
        ok = appendbytes(g_patchedSrc, sizeof(g_patchedSrc), &out, "\nuniform bool isAnimated;\n", strlength("\nuniform bool isAnimated;\n")) && ok;
    }
	if (!findstr(src, "uniform float weightsPerVertex")) {
        ok = appendbytes(g_patchedSrc, sizeof(g_patchedSrc), &out, "\nuniform float weightsPerVertex;\n", strlength("\nuniform float weightsPerVertex;\n")) && ok;
    }
    if (!findstr(src, "smd_diffuseReplacePresent")) {
        ok = appendbytes(g_patchedSrc, sizeof(g_patchedSrc), &out, "\nuniform float smd_diffuseReplacePresent;\n", strlength("\nuniform float smd_diffuseReplacePresent;\n")) && ok;
    }
    if (!findstr(src, "dbm_diffuseColorAndMaskStrength")) {
        ok = appendbytes(g_patchedSrc, sizeof(g_patchedSrc), &out, "\nuniform vec4 dbm_diffuseColorAndMaskStrength;\n", strlength("\nuniform vec4 dbm_diffuseColorAndMaskStrength;\n")) && ok;
    }
    ok = appendbytes(g_patchedSrc, sizeof(g_patchedSrc), &out,
    "void main() {\n"
	"	gl_FragDepth = gl_FragCoord.z;\n"
	"	playerOrigMain();\n"
	"	if (isAnimated && weightsPerVertex > 1.5) {\n"
	"		vec4 highlightColor = vec4(1.0, 0.0, 0.0, 1.0);\n"
	"		fragColor = highlightColor;\n"
	"		gl_FragDepth = 0.0;\n"
	"	}\n"
	"}\n",
        strlength("void main() {\n"
	"	gl_FragDepth = gl_FragCoord.z;\n"
	"	playerOrigMain();\n"
	"	if (isAnimated && weightsPerVertex > 1.5) {\n"
	"		vec4 highlightColor = vec4(1.0, 0.0, 0.0, 1.0);\n"
	"		fragColor = highlightColor;\n"
	"		gl_FragDepth = 0.0;\n"
	"	}\n"
	"}\n")) && ok;
    if (!ok) return (char*)0;
    return g_patchedSrc;
	
	// "void main() {\n"
	// "	gl_FragDepth = gl_FragCoord.z;\n"
	// "	playerOrigMain();\n"
	// "	if (isAnimated && weightsPerVertex > 1.5) {\n"
	// "		bool playerMaterial = (smb_diffuseReplacePresent > 0.5) || (dbm_diffuseColorAndMaskStrength.a > 0.001);\n"
	// "		vec4 highlightColor = playerMaterial ? vec4(1.0, 0.0, 0.0, 1.0) : vec4(0.0, 1.0, 1.0, 1.0);\n"
	// "		fragColor = vec4(1.0, 0.0, 0.0, 1.0);\n"
	// "		gl_FragDepth = 0.0;\n"
	// "#if BLOOM\n"
	// "		bloomColor = highlightColor;\n"
	// "#endif\n"
	// "	}\n"
	// "}\n"
}

/* SHADER PATCHES */

int setHook(void* proc, void* hook, void** orig) {
	MH_STATUS st = MH_CreateHook(proc, hook, orig);

    if (st != MH_OK) {
		int offset = 0;
		char str[128];
		offset += s2ascii("[FAIL] MH create hook fail: ", (str + offset));
		offset += i2ascii((int)(st), (str + offset));
		offset += s2ascii("\n", (str + offset));
		str[offset] = '\0';
		OutputDebugStringA(str);
        return 1;
    }

    if (MH_EnableHook(proc) != MH_OK) {
		OutputDebugStringA("[FAIL] MH enable hook fail\n");
		return 1;
	}
       
	return 0;
}

void APIENTRY Hook_glShaderSource(GLuint shader, GLsizei count, const char* const* string, const GLint* length) {
	// OutputDebugStringA("[GOOD] called shader hook\n");
	
    char gathered[65536];
    size_t sourceLen = 0;
    GatherSource(count, string, length, gathered, sizeof(gathered) - 1, &sourceLen);
	
	bool vertex;
	if (shader < kMaxGlIds && g_shaderType[shader] == 1) vertex = true;
    if (shader < kMaxGlIds && g_shaderType[shader] == 2) vertex = false;

    // if (findstr(gathered, marker) && !isvertex) {
		// int repllen = strlength(repl);
        // g_origGlShaderSource(shader, 1, &repl, &repllen);
		// OutputDebugStringA("[GOOD] shader replaced\n");
		
		// char str[128];
		// strncopy(str, *string, 127);
		// str[127] = '\0';
		// OutputDebugStringA(str);
        // return;
    // }

	bool filter = findstr(gathered, "vertexPos_world") && (findstr(gathered, "animationData") || findstr(gathered, "qRotations")) && !findstr(gathered, "WindState"); // && !findstr(gathered, "hand_bones");
	
	if (vertex) {
		g_shaderPlayerV[shader] = filter;
	}
	if (!vertex) {
		// OutputDebugStringA("[GOOD] copying frag\n");
        strncopy(g_fragmentSrc[shader], gathered, sizeof(g_fragmentSrc[0]));
    }

    // g_origGlShaderSource(shader, count, string, length);
	if (g_origGlShaderSource) g_origGlShaderSource(shader, count, string, length);
}

static GLuint APIENTRY Hook_glCreateShader(GLenum type) {
    GLuint id = g_origGlCreateShader ? g_origGlCreateShader(type) : 0;
    if (id < kMaxGlIds) {
        g_shaderType[id] = (type == GL_VERTEX_SHADER) ? 1 : (type == GL_FRAGMENT_SHADER) ? 2 : 3;
        g_shaderPlayerV[id] = false;
    }
    return id;
}

static void APIENTRY Hook_glAttachShader(GLuint program, GLuint shader) {
    if (program < kMaxGlIds && shader < kMaxGlIds) {
        if (g_shaderPlayerV[shader]) g_programPlayer[program] = true;
        if (g_shaderType[shader] == 2) g_programFragment[program] = shader;
    }
    if (g_origGlAttachShader) g_origGlAttachShader(program, shader);
}

static void APIENTRY Hook_glLinkProgram(GLuint program) {
	// OutputDebugStringA("[GOOD] called link hook\n");
    if (program < kMaxGlIds && g_programPlayer[program]) {
        GLuint frag = g_programFragment[program];
        if (frag < kMaxGlIds && frag && g_origGlShaderSource && g_origGlCompileShader) {
			{
				int offset = 0;
				char str[64];
				offset += s2ascii("[INFO] frag id: ", (str + offset));
				offset += i2ascii((int)(frag), (str + offset));
				offset += s2ascii("\n", (str + offset));
				str[offset] = '\0';
				OutputDebugStringA(str);
			}
			const char* repl = buildPlayerFrag(frag);
			if (repl) {
				int repllen = strlength(repl);
				g_origGlShaderSource(frag, 1, &repl, &repllen);
				g_origGlCompileShader(frag);
				OutputDebugStringA("[GOOD] player shader replaced\n");
			}
			else {
				OutputDebugStringA("[FAIL] repl zero\n");
			}
			
			// char str[128];
			// strncopy(str, *string, 127);
			// str[127] = '\0';
			// OutputDebugStringA(str);
        }
    }
    if (g_origGlLinkProgram) g_origGlLinkProgram(program);
}

static void APIENTRY Hook_glCompileShader(GLuint shader) {
    if (g_origGlCompileShader) g_origGlCompileShader(shader);
}

PROC WINAPI Hook_wglGetProcAddress(LPCSTR name) {
	// OutputDebugStringA("[GOOD] called wgl hook\n");
    PROC proc = g_origWglGetProcAddress ? g_origWglGetProcAddress(name) : nullptr;
    if (!name || !proc) return proc;
	
    if (!strcomp(name, "glShaderSource")) {
        if (!g_origGlShaderSource) {
            g_origGlShaderSource = reinterpret_cast<proto_glShaderSource>(proc);
        }
		OutputDebugStringA("[GOOD] replaced glShaderSource\n");
        return reinterpret_cast<PROC>(&Hook_glShaderSource);
    }
	
	if (!strcomp(name, "glCreateShader")) {
        if (!g_origGlCreateShader) {
            g_origGlCreateShader = reinterpret_cast<proto_glCreateShader>(proc);
        }
		OutputDebugStringA("[GOOD] replaced glCreateShader\n");
        return reinterpret_cast<PROC>(&Hook_glCreateShader);
    }
	
	if (!strcomp(name, "glAttachShader")) {
        if (!g_origGlAttachShader) {
            g_origGlAttachShader = reinterpret_cast<proto_glAttachShader>(proc);
        }
		OutputDebugStringA("[GOOD] replaced glAttachShader\n");
        return reinterpret_cast<PROC>(&Hook_glAttachShader);
    }
	
	if (!strcomp(name, "glCompileShader")) {
        if (!g_origGlCompileShader) {
            g_origGlCompileShader = reinterpret_cast<proto_glCompileShader>(proc);
        }
		OutputDebugStringA("[GOOD] replaced glCompileShader\n");
        return reinterpret_cast<PROC>(&Hook_glCompileShader);
    }
	
	if (!strcomp(name, "glLinkProgram")) {
        if (!g_origGlLinkProgram) {
            g_origGlLinkProgram = reinterpret_cast<proto_glLinkProgram>(proc);
        }
		OutputDebugStringA("[GOOD] replaced glLinkProgram\n");
        return reinterpret_cast<PROC>(&Hook_glLinkProgram);
    }

	// OutputDebugStringA("[BAD] wrong proc\n");
    return proc;
}

DWORD WINAPI InitHookThread(LPVOID lpParam) {	
    if (MH_Initialize() != MH_OK) {
		OutputDebugStringA("[FAIL] MH init fail\n");
        return 1;
    }
	
	HMODULE opengl32 = GetModuleHandleW(L"opengl32.dll");
    if (!opengl32) {
		OutputDebugStringA("[FAIL] failed to get opengl32.dll\n");
        return 0;
    }

    void* target = reinterpret_cast<void*>(GetProcAddress(opengl32, "wglGetProcAddress"));
	{
		int offset = 0;
		char str[128];
		offset += s2ascii("[INFO] wgl addr: 0x", (str + offset));
		offset += i2hex((uint64_t)(target), (str + offset));
		offset += s2ascii("\n", (str + offset));
		str[offset] = '\0';
		OutputDebugStringA(str);
	}
	
	// MEMORY_BASIC_INFORMATION mbi{};
	// if (VirtualQuery(target, &mbi, sizeof(mbi))) {
		// int offset = 0;
		// char str[256];
		// offset += s2ascii("[DIAG] State=", (str + offset));
		// offset += i2hex((uint64_t)(mbi.State), (str + offset));
		// offset += s2ascii(" Protect=", (str + offset));
		// offset += i2hex((uint64_t)(mbi.Protect), (str + offset));
		// offset += s2ascii(" Type=", (str + offset));
		// offset += i2hex((uint64_t)(mbi.Type), (str + offset));
		// offset += s2ascii("\n", (str + offset));
		// str[offset] = '\0';
		// OutputDebugStringA(str);
	// }
	
	// HMODULE hOwner = nullptr;
	// if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
						   // GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
						   // (LPCSTR)target, &hOwner)) {
		// char modName[MAX_PATH];
		// GetModuleFileNameA(hOwner, modName, MAX_PATH);
		// OutputDebugStringA(modName);
	// }
	
	if (setHook(target, reinterpret_cast<void*>(&Hook_wglGetProcAddress), reinterpret_cast<void**>(&g_origWglGetProcAddress))) {
		OutputDebugStringA("[FAIL] setHook fail\n");
        return 1;
    }
	
	// void* target_direct = reinterpret_cast<void*>(GetProcAddress(opengl32, "glShaderSource"));
	// st = MH_CreateHook(target_direct, reinterpret_cast<void*>(&Hook_glShaderSource), reinterpret_cast<void**>(&g_origWglGetProcAddress));

    // if (st != MH_OK) {
		// int offset = 0;
		// char str[128];
		// offset += s2ascii("[FAIL] MH create hook wgl fail: ", (str + offset));
		// offset += i2ascii((int)(st), (str + offset));
		// offset += s2ascii("\n", (str + offset));
		// str[offset] = '\0';
		// OutputDebugStringA(str);
        // // return 1;
    // }

    // if (MH_EnableHook(target_direct) != MH_OK) {
		// OutputDebugStringA("[FAIL] MH enable hook shader fail\n");
        // // return 1;
    // }
	
	OutputDebugStringA("[GOOD] hook set up\n");

    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
		OutputDebugStringA("[GOOD] dllmain\n");
        DisableThreadLibraryCalls(hModule);
        CreateThread(NULL, 0, InitHookThread, NULL, 0, NULL);
    } 
    return TRUE;
}
