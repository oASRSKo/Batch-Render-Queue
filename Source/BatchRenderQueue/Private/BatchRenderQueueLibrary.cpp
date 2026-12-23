#include "BatchRenderQueueLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "ContentBrowserModule.h"
#include "Editor.h"
#include "Framework/Docking/TabManager.h"
#include "HAL/FileManager.h"
#include "IContentBrowserSingleton.h"
#include "LevelSequence.h"
#include "Modules/ModuleManager.h"
#include "MoviePipelineEditorBlueprintLibrary.h"
#include "MoviePipelineExecutor.h"
#include "MoviePipelineOutputSetting.h"
#include "MoviePipelinePrimaryConfig.h"
#include "MoviePipelineQueue.h"
#include "MoviePipelineQueueSubsystem.h"
#include "Runtime/Launch/Resources/Version.h"
#include "UObject/Package.h"
#include "Widgets/Docking/SDockTab.h"

#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
#include "MoviePipelineBasicConfig.h"
#define BATCH_MRQ_HAS_BASIC_CONFIG 1
#else
#define BATCH_MRQ_HAS_BASIC_CONFIG 0
#endif

namespace
{
	/** 把用户输入的路径规范成 Content 路径：支持直接粘贴磁盘路径 */
	FString NormalizeContentFolder(const FString& InFolder)
	{
		FString Folder = InFolder;
		Folder.TrimStartAndEndInline();
		Folder.ReplaceInline(TEXT("\\"), TEXT("/"));

		if (Folder.IsEmpty())
		{
			return TEXT("/Game");
		}

		// 粘贴的是磁盘路径时，把 .../Content/xxx 转成 /Game/xxx
		int32 ContentIndex = Folder.Find(TEXT("/Content/"), ESearchCase::IgnoreCase);
		if (ContentIndex != INDEX_NONE)
		{
			Folder = FString(TEXT("/Game/")) + Folder.Mid(ContentIndex + 9);
		}

		if (!Folder.StartsWith(TEXT("/")))
		{
			Folder = FString(TEXT("/Game/")) + Folder;
		}

		while (Folder.EndsWith(TEXT("/")))
		{
			Folder.LeftChopInline(1);
		}

		return Folder;
	}

	/** 自然排序比较：数字按数值比较 */
	int32 NaturalCompare(const FString& A, const FString& B)
	{
		int32 IndexA = 0;
		int32 IndexB = 0;
		const int32 LenA = A.Len();
		const int32 LenB = B.Len();

		while (IndexA < LenA && IndexB < LenB)
		{
			const TCHAR CharA = A[IndexA];
			const TCHAR CharB = B[IndexB];

			if (FChar::IsDigit(CharA) && FChar::IsDigit(CharB))
			{
				const int32 StartA = IndexA;
				const int32 StartB = IndexB;

				while (IndexA < LenA && FChar::IsDigit(A[IndexA]))
				{
					++IndexA;
				}
				while (IndexB < LenB && FChar::IsDigit(B[IndexB]))
				{
					++IndexB;
				}

				const FString NumberA = A.Mid(StartA, IndexA - StartA);
				const FString NumberB = B.Mid(StartB, IndexB - StartB);
				const int64 ValueA = FCString::Atoi64(*NumberA);
				const int64 ValueB = FCString::Atoi64(*NumberB);

				if (ValueA != ValueB)
				{
					return ValueA < ValueB ? -1 : 1;
				}
				if (NumberA.Len() != NumberB.Len())
				{
					return NumberA.Len() < NumberB.Len() ? -1 : 1;
				}
			}
			else
			{
				const TCHAR LowerA = FChar::ToLower(CharA);
				const TCHAR LowerB = FChar::ToLower(CharB);
				if (LowerA != LowerB)
				{
					return LowerA < LowerB ? -1 : 1;
				}
				++IndexA;
				++IndexB;
			}
		}

		return (LenA - IndexA) - (LenB - IndexB);
	}

	/** 资产数据 -> 序列条目 */
	void AddSequenceEntry(const FAssetData& AssetData, TArray<TSharedPtr<FBatchSequenceEntry>>& OutEntries)
	{
		TSharedPtr<FBatchSequenceEntry> Entry = MakeShared<FBatchSequenceEntry>();
		Entry->AssetName = AssetData.AssetName.ToString();
		Entry->PackagePath = AssetData.PackagePath.ToString();
		Entry->SequencePath = FSoftObjectPath(AssetData.GetObjectPathString());
		Entry->bEnabled = true;
		OutEntries.Add(Entry);
	}

	FARFilter MakeLevelSequenceFilter()
	{
		FARFilter Filter;
		Filter.bRecursivePaths = true;
		Filter.bRecursiveClasses = true;
		Filter.ClassPaths.Add(ULevelSequence::StaticClass()->GetClassPathName());
		return Filter;
	}
}

UMoviePipelineQueue* BatchRenderQueue::GetEditorQueue()
{
	if (!GEditor)
	{
		return nullptr;
	}

	UMoviePipelineQueueSubsystem* QueueSubsystem = GEditor->GetEditorSubsystem<UMoviePipelineQueueSubsystem>();
	return QueueSubsystem ? QueueSubsystem->GetQueue() : nullptr;
}

void BatchRenderQueue::CollectSequencesFromFolder(const FString& ContentFolder, TArray<TSharedPtr<FBatchSequenceEntry>>& OutEntries)
{
	const FString Folder = NormalizeContentFolder(ContentFolder);
	if (Folder.IsEmpty())
	{
		return;
	}

	FARFilter Filter = MakeLevelSequenceFilter();
	Filter.PackagePaths.Add(FName(*Folder));

	TArray<FAssetData> FoundAssets;
	FAssetRegistryModule::GetRegistry().GetAssets(Filter, FoundAssets);

	for (const FAssetData& AssetData : FoundAssets)
	{
		AddSequenceEntry(AssetData, OutEntries);
	}
}

void BatchRenderQueue::CollectSequencesFromSelection(TArray<TSharedPtr<FBatchSequenceEntry>>& OutEntries)
{
	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
	TArray<FAssetData> SelectedAssets;
	ContentBrowserModule.Get().GetSelectedAssets(SelectedAssets);

	for (const FAssetData& AssetData : SelectedAssets)
	{
		UClass* AssetClass = AssetData.GetClass();
		if (AssetClass && AssetClass->IsChildOf(ULevelSequence::StaticClass()))
		{
			AddSequenceEntry(AssetData, OutEntries);
		}
	}
}

void BatchRenderQueue::CollectPresetAssetPaths(TArray<FString>& OutPaths)
{
	FARFilter Filter;
	Filter.bRecursivePaths = true;
	Filter.bRecursiveClasses = true;
	Filter.ClassPaths.Add(UMoviePipelinePrimaryConfig::StaticClass()->GetClassPathName());

	TArray<FAssetData> FoundAssets;
	FAssetRegistryModule::GetRegistry().GetAssets(Filter, FoundAssets);

	for (const FAssetData& AssetData : FoundAssets)
	{
		OutPaths.Add(AssetData.GetObjectPathString());
	}

	OutPaths.Sort([](const FString& A, const FString& B)
	{
		return NaturalCompare(FSoftObjectPath(A).GetAssetName(), FSoftObjectPath(B).GetAssetName()) < 0;
	});
}

void BatchRenderQueue::SortSequencesNaturally(TArray<TSharedPtr<FBatchSequenceEntry>>& Entries)
{
	Entries.Sort([](const TSharedPtr<FBatchSequenceEntry>& A, const TSharedPtr<FBatchSequenceEntry>& B)
	{
		return NaturalCompare(A->AssetName, B->AssetName) < 0;
	});
}

FString BatchRenderQueue::GetJobSequenceName(const UMoviePipelineExecutorJob* Job)
{
	if (!Job)
	{
		return TEXT("Job");
	}

	FString SequenceName = Job->Sequence.GetAssetName();
	if (SequenceName.IsEmpty())
	{
		SequenceName = Job->JobName;
	}
	if (SequenceName.IsEmpty())
	{
		SequenceName = TEXT("Job");
	}

	return SequenceName;
}

FString BatchRenderQueue::SanitizeFileName(const FString& InName)
{
	FString Result = InName;
	const FString InvalidChars = TEXT("\\/:*?\"<>|");
	for (int32 Index = 0; Index < InvalidChars.Len(); ++Index)
	{
		Result.ReplaceCharInline(InvalidChars[Index], TEXT('_'));
	}
	Result.TrimStartAndEndInline();
	return Result.IsEmpty() ? TEXT("Job") : Result;
}

void BatchRenderQueue::ApplyPreset(UMoviePipelineExecutorJob* Job, UMoviePipelinePrimaryConfig* Preset)
{
	if (!Job || !Preset)
	{
		return;
	}

	Job->Modify();

	// 这里刻意用 SetConfiguration 而不是 SetPresetOrigin：
	// 记录“预设来源”后，MRQ 在渲染开始时会用预设资产覆盖任务配置
	// （见 UMoviePipeline::Initialize），导致每个任务单独设置的输出目录被还原成预设里的路径。
	// SetConfiguration 内部会先清空任务原有设置再复制预设内容，所以结果就是“预设本身”。
	Job->SetConfiguration(Preset);

	// 注意：这里刻意不调用 EnsureJobHasDefaultSettings。
	// 工程默认设置里硬编码了 JPG 输出（MoviePipelineImageSequenceOutput_JPG）和 DeferredPassBase，
	// 在预设之上再补默认设置会得到“预设的 PNG + 默认的 JPG”两份输出。
	// 引擎里手动套预设时同样不会补默认设置。
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
	// 标记默认设置已处理，避免之后切配置模式等操作又自动把默认设置补进来
	Job->MarkLegacyPresetDefaultsAsInitialized();
#endif
}

void BatchRenderQueue::ClearPresetOrigin(UMoviePipelineExecutorJob* Job)
{
	if (!Job || !Job->GetPresetOrigin())
	{
		return;
	}

	// SetConfiguration 会把传入的配置复制到任务并清空“预设来源”。
	// 这里先用当前配置做一份快照再回写：既保留任务已有的设置，又能断开来源，
	// 避免渲染开始前被预设覆盖。
	UMoviePipelinePrimaryConfig* Snapshot = DuplicateObject<UMoviePipelinePrimaryConfig>(Job->GetConfiguration(), GetTransientPackage());
	if (Snapshot)
	{
		Job->Modify();
		Job->SetConfiguration(Snapshot);
	}
}

bool BatchRenderQueue::CopyConfiguration(UMoviePipelineExecutorJob* From, UMoviePipelineExecutorJob* To)
{
	if (!From || !To || From == To)
	{
		return false;
	}

	// 图形（Graph）模式不走这套配置，直接跳过
	if (From->IsUsingGraphConfiguration())
	{
		return false;
	}

	To->Modify();
	To->GetConfiguration()->CopyFrom(From->GetConfiguration());
	ClearPresetOrigin(To);
	return true;
}

bool BatchRenderQueue::SetJobOutputDirectory(UMoviePipelineExecutorJob* Job, const FString& AbsoluteDirectory, bool bCreateFolder)
{
	if (!Job)
	{
		return false;
	}

	FString Directory = AbsoluteDirectory;
	FPaths::NormalizeDirectoryName(Directory);
	if (Directory.IsEmpty())
	{
		return false;
	}

	if (bCreateFolder)
	{
		IFileManager::Get().MakeDirectory(*Directory, true);
	}

	// 渲染开始前 MRQ 会用“预设来源”覆盖任务配置，先断开来源，保证输出目录不被还原
	ClearPresetOrigin(Job);

	UMoviePipelinePrimaryConfig* Config = Job->GetConfiguration();
	if (!Config)
	{
		return false;
	}

	Job->Modify();
	Config->Modify();

	UMoviePipelineOutputSetting* OutputSetting = Config->FindSetting<UMoviePipelineOutputSetting>(/*bIncludeDisabledSettings*/ true);
	if (!OutputSetting)
	{
		OutputSetting = Cast<UMoviePipelineOutputSetting>(Config->FindOrAddSettingByClass(UMoviePipelineOutputSetting::StaticClass(), /*bIncludeDisabledSettings*/ true));
	}

	if (!OutputSetting)
	{
		return false;
	}

	OutputSetting->OutputDirectory.Path = Directory;

#if BATCH_MRQ_HAS_BASIC_CONFIG
	// 5.8 起的“基础配置”模式：输出目录在 BasicConfig 上
	if (Job->IsUsingBasicConfiguration())
	{
		if (UMoviePipelineBasicConfig* BasicConfig = Job->GetBasicConfig())
		{
			BasicConfig->OutputDirectory.Path = Directory;
			BasicConfig->bOverride_OutputDirectory = true;
		}
	}
#endif

	return true;
}

FString BatchRenderQueue::BuildJobOutputDirectory(const FString& RootDirectory, const FString& SequenceName, bool bCreatePerSequenceFolder)
{
	FString FullDirectory = bCreatePerSequenceFolder
		? FPaths::Combine(RootDirectory, SanitizeFileName(SequenceName))
		: RootDirectory;

	FullDirectory = FPaths::ConvertRelativePathToFull(FullDirectory);
	FPaths::NormalizeDirectoryName(FullDirectory);
	return FullDirectory;
}

void BatchRenderQueue::OpenQueueTab()
{
	// MRQ 的队列标签名在 MovieRenderPipelineEditor 里是 "MoviePipelineQueue"，
	// 但对应的静态成员没有导出，这里直接用同名标签（找不到时再退回配置编辑器标签）
	static const FName QueueTabNames[] = { FName(TEXT("MoviePipelineQueue")), FName(TEXT("MovieRenderPipeline")) };
	for (const FName& TabName : QueueTabNames)
	{
		if (FGlobalTabmanager::Get()->TryInvokeTab(FTabId(TabName)).IsValid())
		{
			return;
		}
	}
}
