#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UObject/SoftObjectPath.h"
#include "BatchRenderQueueSettings.generated.h"

/**
 * 批量渲染助手的面板设置（保存在 EditorPerProjectUserSettings，重启编辑器后保留）
 */
UCLASS(config = EditorPerProjectUserSettings)
class UBatchRenderQueueSettings : public UObject
{
	GENERATED_BODY()

public:
	UBatchRenderQueueSettings();

	static UBatchRenderQueueSettings* Get();

	/** 关卡序列所在的 Content 文件夹，例如 /Game/产物/12_14/cines */
	UPROPERTY(config)
	FString SequenceFolder;

	/** true: 扫描内容浏览器当前选中的资产，而不是上面的文件夹 */
	UPROPERTY(config)
	bool bUseContentBrowserSelection = false;

	/** 上一次使用的渲染预设资产 */
	UPROPERTY(config)
	FSoftObjectPath LastPresetAsset;

	/** 生成前清空当前渲染队列 */
	UPROPERTY(config)
	bool bClearQueueBeforeGenerate = true;

	/** 为每个序列创建以序列名命名的子文件夹 */
	UPROPERTY(config)
	bool bCreatePerSequenceFolder = true;

	/** 生成完成后自动打开影片渲染队列窗口 */
	UPROPERTY(config)
	bool bOpenQueueAfterGenerate = true;

	void Save();
};
