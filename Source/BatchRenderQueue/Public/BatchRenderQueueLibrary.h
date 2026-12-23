#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class ULevelSequence;
class UMoviePipelineExecutorJob;
class UMoviePipelinePrimaryConfig;
class UMoviePipelineQueue;

/** 预设的处理方式 */
enum class EBatchPresetMode : uint8
{
	/** 不套用预设，保留任务当前配置 */
	None,

	/** 复制本批次/队列第一个任务的配置到其余任务 */
	CopyFromFirst,

	/** 套用指定的传统渲染预设资产（MoviePipelinePrimaryConfig） */
	Asset,
};

/** 扫描到的一个关卡序列 */
struct FBatchSequenceEntry
{
	/** 资产名，例如 c1 */
	FString AssetName;

	/** 所在 Content 文件夹，例如 /Game/产物/12_14/cines */
	FString PackagePath;

	/** 序列资产路径 */
	FSoftObjectPath SequencePath;

	/** 是否参与生成 */
	bool bEnabled = true;
};

/** 预设下拉框中的一项 */
struct FBatchPresetEntry
{
	FString Label;
	EBatchPresetMode Mode = EBatchPresetMode::None;
	FSoftObjectPath PresetPath;
};

/**
 * 批量渲染队列的通用操作
 */
namespace BatchRenderQueue
{
	/** 取得编辑器当前的 MRQ 队列 */
	UMoviePipelineQueue* GetEditorQueue();

	/** 扫描文件夹下所有关卡序列（递归） */
	void CollectSequencesFromFolder(const FString& ContentFolder, TArray<TSharedPtr<FBatchSequenceEntry>>& OutEntries);

	/** 取内容浏览器当前选中的关卡序列 */
	void CollectSequencesFromSelection(TArray<TSharedPtr<FBatchSequenceEntry>>& OutEntries);

	/** 收集工程内所有传统渲染预设资产路径（MoviePipelinePrimaryConfig） */
	void CollectPresetAssetPaths(TArray<FString>& OutPaths);

	/** 按自然顺序排序（c1, c2, ..., c10 而不是 c1, c10, c2） */
	void SortSequencesNaturally(TArray<TSharedPtr<FBatchSequenceEntry>>& Entries);

	/** 取任务对应的序列名（用于文件夹命名） */
	FString GetJobSequenceName(const UMoviePipelineExecutorJob* Job);

	/** 去掉文件名中的非法字符 */
	FString SanitizeFileName(const FString& InName);

	/** 套用传统渲染预设（复制预设内容，但不记录“预设来源”，否则渲染时会被预设覆盖） */
	void ApplyPreset(UMoviePipelineExecutorJob* Job, UMoviePipelinePrimaryConfig* Preset);

	/**
	 * 清掉任务的“预设来源（PresetOrigin）”，同时保留任务当前的配置内容。
	 * MRQ 在渲染开始时会用预设来源覆盖任务配置（UMoviePipeline::Initialize），
	 * 所以给任务单独设置输出目录前必须先断开来源，否则会被还原成预设里的路径。
	 */
	void ClearPresetOrigin(UMoviePipelineExecutorJob* Job);

	/** 把 From 的配置复制给 To（仅传统预设模式） */
	bool CopyConfiguration(UMoviePipelineExecutorJob* From, UMoviePipelineExecutorJob* To);

	/** 写入任务输出目录，并按需创建文件夹 */
	bool SetJobOutputDirectory(UMoviePipelineExecutorJob* Job, const FString& AbsoluteDirectory, bool bCreateFolder);

	/** 计算任务的输出目录：根目录[/序列名] */
	FString BuildJobOutputDirectory(const FString& RootDirectory, const FString& SequenceName, bool bCreatePerSequenceFolder);

	/** 打开影片渲染队列窗口 */
	void OpenQueueTab();
}
