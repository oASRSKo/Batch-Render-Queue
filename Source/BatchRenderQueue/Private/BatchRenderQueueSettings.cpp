#include "BatchRenderQueueSettings.h"

UBatchRenderQueueSettings::UBatchRenderQueueSettings()
{
	SequenceFolder = TEXT("");
}

UBatchRenderQueueSettings* UBatchRenderQueueSettings::Get()
{
	static bool bConfigLoaded = false;

	UBatchRenderQueueSettings* Settings = GetMutableDefault<UBatchRenderQueueSettings>();
	if (Settings && !bConfigLoaded)
	{
		// 只在第一次取用时读入 ini，避免覆盖用户正在编辑但尚未保存的输入
		Settings->LoadConfig();
		bConfigLoaded = true;
	}
	return Settings;
}

void UBatchRenderQueueSettings::Save()
{
	SaveConfig();
}
