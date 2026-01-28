#include "main.h"

#define LIGHT_MAX (5)


//============================================================================
// 構造体
//============================================================================

// ライト種別
enum LIGHT_TYPE
{
	LIGHT_NONE,
	LIGHT_DIRECTIONAL,
	LIGHT_POINT,
	LIGHT_TYPE_NUM
};

enum CULL_MODE
{
	CULL_MODE_NONE,
	CULL_MODE_BACK,
	CULL_MODE_FRONT,
	CULL_MODE_NUM

};

enum BLEND_MODE
{
	BLEND_MODE_NONE,
	BLEND_MODE_ALPHABEND,
	BLEND_MODE_ADD,
	BLEND_MODE_NUM
};


//============================================================================
//
//============================================================================

struct METERIAL
{
	XMFLOAT4 Ambiant;
	XMFLOAT4 DIFFUSE;
	XMFLOAT4 SPECULAR;
	XMFLOAT4 EMISSION;
	float Shininess;
	int noTexSampling;
};

struct LIGHT
{
	XMFLOAT4 Direction;
	XMFLOAT3 Position;
	XMFLOAT3 Diffuse;
	XMFLOAT4 Ambient;
	float Attenuation;
	int Type;
	int Enable;
};

//============================================================================
// 関数プロトタイプ
//=============================================================================
class Renderer
{
protected:
	HRESULT InitRender(HINSTANCE hInstance, HWND hWnd, BOOL bWindow);
	void UninitRender(void);

	void ClearRender(void);
	void PresentRender(void);

	ID3D11Device* GetDevice(void);
	ID3D11DeviceContext* GetDeviceContext(void);
};






