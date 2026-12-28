// ServerLogo.asi - show a big server logo while GTA SA (1.0 US) is loading
// Build: Visual Studio, DLL, x86, DirectX SDK (June 2010), output name ServerLogo.asi
#include <windows.h>
#include <d3d9.h>
#include <d3dx9.h>
#include <string.h>
#pragma comment(lib, "d3dx9.lib")

typedef HRESULT (__stdcall *Present_t)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
static Present_t oPresent;
static IDirect3DTexture9* logo;
static D3DXIMAGE_INFO info;
static bool tried;

struct Vertex { float x, y, z, rhw; DWORD color; float u, v; };

static void Quad(IDirect3DDevice9* d, float x, float y, float w, float h, DWORD c) {
    x -= 0.5f; y -= 0.5f;
    Vertex q[4] = { {x,y,0,1,c,0,0}, {x+w,y,0,1,c,1,0}, {x,y+h,0,1,c,0,1}, {x+w,y+h,0,1,c,1,1} };
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(Vertex));
}

static void Draw(IDirect3DDevice9* d) {
if (!tried) {
        tried = true;
        char path[MAX_PATH];
        HMODULE self = NULL;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&info, &self);
        GetModuleFileNameA(self, path, MAX_PATH);
        strcpy(strrchr(path, '\\') + 1, "server_logo.png");
        D3DXCreateTextureFromFileExA(d, path, D3DX_DEFAULT_NONPOW2, D3DX_DEFAULT_NONPOW2,
            1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, &info, NULL, &logo);
    }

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
        float area = sh * 0.80f; // bottom 20% stays visible for the % counter

        // black background hides the original logos
        d->SetTexture(0, NULL);
        d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
        d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
        d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        Quad(d, 0, 0, sw, area, 0xFF000000);

        // logo, centered, keeping aspect ratio
        float sx = sw * 0.90f / info.Width, sy = area * 0.90f / info.Height;
        float s = sx < sy ? sx : sy;
        float w = info.Width * s, h = info.Height * s;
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

static HRESULT __stdcall hkPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* e) {
    if (*(int*)0xC8D4C0 < 9) Draw(d);
    return oPresent(d, a, b, c, e);
}

static DWORD WINAPI Init(LPVOID) {
    IDirect3DDevice9** dev = (IDirect3DDevice9**)0xC97C28;
    while (!*dev) Sleep(10);
    void** vt = *(void***)*dev;
    DWORD old;
    VirtualProtect(&vt[17], sizeof(void*), PAGE_EXECUTE_READWRITE, &old);
    oPresent = (Present_t)vt[17];
    vt[17] = (void*)hkPresent;
    VirtualProtect(&vt[17], sizeof(void*), old, &old);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        CloseHandle(CreateThread(NULL, 0, Init, NULL, 0, NULL));
    }
    return TRUE;
}
