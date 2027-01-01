#include "FcEngine.h"

int WINAPI wWinMain(
	HINSTANCE hInstance,
	HINSTANCE,
	PWSTR,
	int nCmdShow)
{
	FcEngine::FEngine engine;
	return engine.Run(
		hInstance,
		L"FcEditor",
		L"FcEditorWindowClass",
		nCmdShow,
		FcEngine::RenderBackend::DirectX12);
}
