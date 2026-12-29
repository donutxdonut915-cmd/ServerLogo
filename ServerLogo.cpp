// ServerLogo.asi - full screen logo + music while GTA SA (1.0 US) is loading
// Files next to the .asi: server_logo.png, server_music.mp3 (optional)
// Writes ServerLogo.log for troubleshooting
#include <windows.h>
#include <mmsystem.h>
#include <d3d9.h>
#include <d3dx9.h>
#include <stdio.h>
#include <string.h>
#pragma comment(lib, "d3dx9.lib")
#pragma comment(lib, "winmm.lib")

typedef HRESULT (__stdcall *Present_t)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
static Present_t oPresent;
static IDirect3DTexture9* logo;
static IDirect3DDevice9* owner;
static D3DXIMAGE_INFO info;
static int tries;
static HMODULE self;

struct Vertex { float x, y, z, rhw; DWORD color; float u, v; };

// full path of a file in the same folder as this .asi
static void NearAsi(const char* name, char* out) {
    out[0] = 0;
    GetModuleFileNameA(self, out, MAX_PATH);
    char* slash = strrchr(out, '\\');
    if (slash && (slash - out) + strlen(name) + 2 < MAX_PATH) strcpy(slash + 1, name);
}

static void Log(const char* text, long value) {
    static bool first = true;
    char path[MAX_PATH];
    NearAsi("ServerLogo.log", path);
    FILE* f = fopen(path, first ? "w" : "a");
    first = false;
    if (!f) return;
    fprintf(f, "%s %ld (0x%08lX)\n", text, value, (unsigned long)value);
    fclose(f);
}

static void Quad(IDirect3DDevice9* d, float x, float y, float w, float h, DWORD c) {
    x -= 0.5f; y -= 0.5f;
    Vertex q[4] = { {x,y,0,1,c,0,0}, {x+w,y,0,1,c,1,0}, {x,y+h,0,1,c,0,1}, {x+w,y+h,0,1,c,1,1} };
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(Vertex));
}

static void LoadLogo(IDirect3DDevice9* d) {
    if (owner != d) { owner = d; logo = NULL; tries = 0; }
    if (logo || tries >= 300) return;
    tries++;
    char path[MAX_PATH];
    NearAsi("server_logo.png", path);
    HRESULT hr = D3DXCreateTextureFromFileExA(d, path, D3DX_DEFAULT_NONPOW2, D3DX_DEFAULT_NONPOW2,
        1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, &info, NULL, &logo);
    if (FAILED(hr)) {
        logo = NULL;
        if (tries == 1 || tries == 300) Log("image load FAILED", hr);
    } else {
        Log("image loaded, try", tries);
    }
}

static void Draw(IDirect3DDevice9* d) {
    LoadLogo(d);
    if (!logo) return;

    D3DVIEWPORT9 vp;
    IDirect3DStateBlock9* sb = NULL;
    if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &sb))) return;
    d->GetViewport(&vp);

    if (SUCCEEDED(d->BeginScene())) {
        d->SetPixelShader(NULL);
        d->SetVertexShader(NULL);
        d->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        d->SetRenderState(D3DRS_ZENABLE, FALSE);
        d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        d->SetRenderState(D3DRS_FOGENABLE, FALSE);
        d->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

        float sw = (float)vp.Width, sh = (float)vp.Height;

        // black background
        d->SetTexture(0, NULL);
        d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        Quad(d, 0, 0, sw, sh, 0xFF000000);

        // logo, full screen
        d->SetTexture(0, logo);
        d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        Quad(d, 0, 0, sw, sh, 0xFFFFFFFF);
        d->EndScene();
    }
    sb->Apply();
    sb->Release();
}

static void Music(bool on) {
    static int state = 0; // 0 = not started, 1 = playing, 2 = done
    if (on && state == 0) {
        state = 1;
        char path[MAX_PATH], cmd[MAX_PATH + 64];
        NearAsi("server_music.mp3", path);
        sprintf(cmd, "open \"%s\" type mpegvideo alias srvmusic", path);
        MCIERROR err = mciSendStringA(cmd, NULL, 0, NULL);
        Log("music open result", (long)err);
        if (!err) {
            mciSendStringA("setaudio srvmusic volume to 500", NULL, 0, NULL); // 0-1000
            mciSendStringA("play srvmusic repeat", NULL, 0, NULL);
        }
    } else if (!on && state == 1) {
        state = 2;
        mciSendStringA("close srvmusic", NULL, 0, NULL);
    }
}

static HRESULT __stdcall hkPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* e) {
    static int last = -1;
    int st = *(int*)0xC8D4C0;
    if (st != last) { last = st; Log("game state", st); }
    bool loading = st < 9; // below 9 = still loading
    Music(loading);
    if (loading) Draw(d);
    return oPresent(d, a, b, c, e);
}

static DWORD WINAPI Init(LPVOID) {
    Log("asi loaded", 1);
    IDirect3DDevice9** dev = (IDirect3DDevice9**)0xC97C28;
    while (!*dev) Sleep(10);
    void** vt = *(void***)*dev;
    DWORD old;
    VirtualProtect(&vt[17], sizeof(void*), PAGE_EXECUTE_READWRITE, &old);
    oPresent = (Present_t)vt[17];
    vt[17] = (void*)hkPresent;
    VirtualProtect(&vt[17], sizeof(void*), old, &old);
    Log("hooked", 1);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = h;
        DisableThreadLibraryCalls(h);
        CloseHandle(CreateThread(NULL, 0, Init, NULL, 0, NULL));
    }
    return TRUE;
}
