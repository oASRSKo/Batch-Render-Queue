#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

class SDockTab;
class FSpawnTabArgs;

/**
 * 批量渲染队列助手模块
 * 提供一个独立面板：批量把关卡序列加入 MRQ 队列、套用预设、创建输出文件夹并写入每个任务的输出目录。
 */
class FBatchRenderQueueModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	/** 打开批量渲染助手面板 */
	void OpenPanel();

private:
	TSharedRef<SDockTab> SpawnPanelTab(const FSpawnTabArgs& Args);
	void RegisterMenus();
};
