#include "SBatchRenderQueuePanel.h"

#include "AssetRegistry/AssetData.h"
#include "BatchRenderQueueSettings.h"
#include "ContentBrowserModule.h"
#include "DesktopPlatformModule.h"
#include "Framework/Notifications/NotificationManager.h"
#include "IContentBrowserSingleton.h"
#include "IDesktopPlatform.h"
#include "LevelSequence.h"
#include "Modules/ModuleManager.h"
#include "MoviePipelineEditorBlueprintLibrary.h"
#include "MoviePipelineExecutor.h"
#include "MoviePipelinePrimaryConfig.h"
#include "MoviePipelineQueue.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"

namespace
{
	/** 本次编辑器会话内记住的输出根目录（按需求不跨启动保存） */
	FString GLastOutputRootDirectory;

	const TCHAR* const IntroText = TEXT("流程：选序列文件夹 → 选渲染预设 → 选输出根目录 → 点“一键生成渲染任务”。生成完在渲染队列里点 Render 即可。");
}

void SBatchRenderQueuePanel::Construct(const FArguments& InArgs)
{
	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();

	OutputRootDirectory = GLastOutputRootDirectory;
	StatusMessage = IntroText;

	RefreshPresetList();
	if (!Settings->SequenceFolder.IsEmpty() || Settings->bUseContentBrowserSelection)
	{
		RefreshSequenceList();
	}

	ChildSlot
	[
		SNew(SVerticalBox)

		// 说明
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 10.f, 10.f, 4.f))
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
			.Padding(FMargin(8.f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(IntroText))
				.AutoWrapText(true)
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			]
		]

		// 1. 序列来源
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 8.f, 10.f, 2.f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("1. 关卡序列来源")))
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 2.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(FMargin(0.f, 0.f, 6.f, 0.f))
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("内容文件夹")))
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			[
				SNew(SEditableTextBox)
				.HintText(FText::FromString(TEXT("/Game/产物/12_14/cines")))
				.ToolTipText(FText::FromString(TEXT("扫描该文件夹（含子文件夹）下所有关卡序列；也可以直接粘贴磁盘路径")))
				.Text_Lambda([]()
				{
					return FText::FromString(UBatchRenderQueueSettings::Get()->SequenceFolder);
				})
				.OnTextChanged_Lambda([](const FText& NewText)
				{
					UBatchRenderQueueSettings::Get()->SequenceFolder = NewText.ToString();
				})
				.IsEnabled(this, &SBatchRenderQueuePanel::IsFolderTextBoxEnabled)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(FMargin(6.f, 0.f, 0.f, 0.f))
			[
				SNew(SButton)
				.Text(FText::FromString(TEXT("取选中路径")))
				.ToolTipText(FText::FromString(TEXT("把内容浏览器里选中资产（或文件夹）的路径填入左边")))
				.OnClicked(this, &SBatchRenderQueuePanel::OnUseSelectedPathClicked)
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 2.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SCheckBox)
				.IsChecked(this, &SBatchRenderQueuePanel::GetUseSelectionCheckState)
				.OnCheckStateChanged(this, &SBatchRenderQueuePanel::OnUseSelectionCheckChanged)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("使用内容浏览器当前选中的序列")))
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SButton)
				.Text(FText::FromString(TEXT("刷新序列列表")))
				.OnClicked_Lambda([this]()
				{
					RefreshSequenceList();
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 2.f))
		[
			SNew(STextBlock)
			.Text(this, &SBatchRenderQueuePanel::GetSequenceSummaryText)
			.ColorAndOpacity(FSlateColor::UseSubduedForeground())
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		.Padding(FMargin(10.f, 2.f, 10.f, 6.f))
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
			.Padding(FMargin(2.f))
			[
				SAssignNew(SequenceListView, SListView<TSharedPtr<FBatchSequenceEntry>>)
				.ListItemsSource(&SequenceItems)
				.OnGenerateRow(this, &SBatchRenderQueuePanel::OnGenerateSequenceRow)
				.SelectionMode(ESelectionMode::None)
			]
		]

		// 2. 渲染预设
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 6.f, 10.f, 2.f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("2. 渲染预设（Movie Pipeline 预设资产）")))
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 2.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			[
				SAssignNew(PresetComboBox, SComboBox<TSharedPtr<FBatchPresetEntry>>)
				.OptionsSource(&PresetItems)
				.InitiallySelectedItem(SelectedPreset)
				.OnGenerateWidget(this, &SBatchRenderQueuePanel::OnGeneratePresetWidget)
				.OnSelectionChanged(this, &SBatchRenderQueuePanel::OnPresetSelectionChanged)
				[
					SNew(STextBlock).Text(this, &SBatchRenderQueuePanel::GetSelectedPresetLabel)
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(FMargin(6.f, 0.f, 0.f, 0.f))
			[
				SNew(SButton)
				.Text(FText::FromString(TEXT("刷新预设")))
				.OnClicked_Lambda([this]()
				{
					RefreshPresetList();
					SetStatus(TEXT("预设列表已刷新"));
					return FReply::Handled();
				})
			]
		]

		// 3. 输出目录
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 6.f, 10.f, 2.f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("3. 输出目录")))
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 2.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(FMargin(0.f, 0.f, 6.f, 0.f))
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("输出根目录")))
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			[
				SNew(SEditableTextBox)
				.HintText(FText::FromString(TEXT("例如 D:/Renders/12_14")))
				.Text_Lambda([this]()
				{
					return FText::FromString(OutputRootDirectory);
				})
				.OnTextChanged_Lambda([this](const FText& NewText)
				{
					OutputRootDirectory = NewText.ToString();
					GLastOutputRootDirectory = OutputRootDirectory;
				})
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(FMargin(6.f, 0.f, 0.f, 0.f))
			[
				SNew(SButton)
				.Text(FText::FromString(TEXT("浏览...")))
				.OnClicked(this, &SBatchRenderQueuePanel::OnBrowseOutputRootClicked)
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 2.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SCheckBox)
				.IsChecked(this, &SBatchRenderQueuePanel::GetCreateFolderCheckState)
				.OnCheckStateChanged(this, &SBatchRenderQueuePanel::OnCreateFolderCheckChanged)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("为每个序列创建同名子文件夹（c1、c2 …），并把任务输出目录指向它")))
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SCheckBox)
				.IsChecked(this, &SBatchRenderQueuePanel::GetClearQueueCheckState)
				.OnCheckStateChanged(this, &SBatchRenderQueuePanel::OnClearQueueCheckChanged)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("生成前清空当前渲染队列")))
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SCheckBox)
				.IsChecked(this, &SBatchRenderQueuePanel::GetOpenAfterGenerateCheckState)
				.OnCheckStateChanged(this, &SBatchRenderQueuePanel::OnOpenAfterGenerateCheckChanged)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("生成后自动打开影片渲染队列窗口")))
				]
			]
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 6.f))
		[
			SNew(SSeparator)
		]

		// 主操作
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 2.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			[
				SNew(SButton)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.ContentPadding(FMargin(20.f, 8.f))
				.OnClicked(this, &SBatchRenderQueuePanel::OnGenerateClicked)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("一键生成渲染任务")))
					.Font(FAppStyle::GetFontStyle("NormalFontBold"))
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(FMargin(6.f, 0.f, 0.f, 0.f))
			[
				SNew(SButton)
				.VAlign(VAlign_Center)
				.ContentPadding(FMargin(12.f, 8.f))
				.OnClicked(this, &SBatchRenderQueuePanel::OnOpenQueueClicked)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("打开渲染队列")))
				]
			]
		]

		// 次要操作
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 2.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			[
				SNew(SButton)
				.HAlign(HAlign_Center)
				.ContentPadding(FMargin(8.f, 5.f))
				.ToolTipText(FText::FromString(TEXT("对队列里已有的任务重新套用上方的渲染预设")))
				.OnClicked(this, &SBatchRenderQueuePanel::OnApplyPresetClicked)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("套用预设到现有任务")))
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			.Padding(FMargin(6.f, 0.f, 0.f, 0.f))
			[
				SNew(SButton)
				.HAlign(HAlign_Center)
				.ContentPadding(FMargin(8.f, 5.f))
				.ToolTipText(FText::FromString(TEXT("按序列名重新创建文件夹，并重设队列里每个任务的输出目录")))
				.OnClicked(this, &SBatchRenderQueuePanel::OnResetOutputDirsClicked)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("重设现有任务输出目录")))
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(FMargin(6.f, 0.f, 0.f, 0.f))
			[
				SNew(SButton)
				.HAlign(HAlign_Center)
				.ContentPadding(FMargin(8.f, 5.f))
				.OnClicked(this, &SBatchRenderQueuePanel::OnClearQueueClicked)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("清空队列")))
				]
			]
		]

		// 状态
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(FMargin(10.f, 4.f, 10.f, 10.f))
		[
			SNew(STextBlock)
			.Text(this, &SBatchRenderQueuePanel::GetStatusText)
			.AutoWrapText(true)
			.ColorAndOpacity(FSlateColor::UseSubduedForeground())
		]
	];
}

TSharedRef<ITableRow> SBatchRenderQueuePanel::OnGenerateSequenceRow(TSharedPtr<FBatchSequenceEntry> Item, const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<TSharedPtr<FBatchSequenceEntry>>, OwnerTable)
		.Padding(FMargin(2.f, 1.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SCheckBox)
				.IsChecked_Lambda([Item]()
				{
					return Item->bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
				})
				.OnCheckStateChanged_Lambda([Item](ECheckBoxState NewState)
				{
					Item->bEnabled = (NewState == ECheckBoxState::Checked);
				})
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			.VAlign(VAlign_Center)
			.Padding(FMargin(6.f, 0.f))
			[
				SNew(STextBlock).Text(FText::FromString(Item->AssetName))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Item->PackagePath))
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			]
		];
}

TSharedRef<SWidget> SBatchRenderQueuePanel::OnGeneratePresetWidget(TSharedPtr<FBatchPresetEntry> Item)
{
	return SNew(STextBlock)
		.Text(FText::FromString(Item.IsValid() ? Item->Label : FString()))
		.ToolTipText(FText::FromString(Item.IsValid() ? Item->PresetPath.ToString() : FString()));
}

void SBatchRenderQueuePanel::OnPresetSelectionChanged(TSharedPtr<FBatchPresetEntry> Item, ESelectInfo::Type SelectInfo)
{
	SelectedPreset = Item;

	if (Item.IsValid() && Item->Mode == EBatchPresetMode::Asset)
	{
		UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();
		Settings->LastPresetAsset = Item->PresetPath;
		Settings->Save();
	}
}

void SBatchRenderQueuePanel::RefreshSequenceList()
{
	SequenceItems.Reset();

	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();

	if (Settings->bUseContentBrowserSelection)
	{
		BatchRenderQueue::CollectSequencesFromSelection(SequenceItems);
	}
	else if (!Settings->SequenceFolder.IsEmpty())
	{
		BatchRenderQueue::CollectSequencesFromFolder(Settings->SequenceFolder, SequenceItems);
	}

	BatchRenderQueue::SortSequencesNaturally(SequenceItems);

	if (SequenceListView.IsValid())
	{
		SequenceListView->RequestListRefresh();
	}

	if (SequenceItems.Num() == 0)
	{
		if (!Settings->bUseContentBrowserSelection && Settings->SequenceFolder.IsEmpty())
		{
			SetStatus(TEXT("请先填写关卡序列所在的内容文件夹（或勾选“使用内容浏览器当前选中的序列”）"));
		}
		else
		{
			SetStatus(TEXT("没有扫描到关卡序列，请检查文件夹路径（示例：/Game/产物/12_14/cines）"));
		}
	}
	else
	{
		SetStatus(FString::Printf(TEXT("已扫描到 %d 个关卡序列"), SequenceItems.Num()));
	}
}

void SBatchRenderQueuePanel::RefreshPresetList()
{
	PresetItems.Reset();

	TSharedPtr<FBatchPresetEntry> NoneEntry = MakeShared<FBatchPresetEntry>();
	NoneEntry->Mode = EBatchPresetMode::None;
	NoneEntry->Label = TEXT("（不套用预设，保留任务当前配置）");
	PresetItems.Add(NoneEntry);

	TSharedPtr<FBatchPresetEntry> CopyEntry = MakeShared<FBatchPresetEntry>();
	CopyEntry->Mode = EBatchPresetMode::CopyFromFirst;
	CopyEntry->Label = TEXT("（复制第一个任务的配置到其余任务）");
	PresetItems.Add(CopyEntry);

	TArray<FString> PresetPaths;
	BatchRenderQueue::CollectPresetAssetPaths(PresetPaths);

	for (const FString& PresetPath : PresetPaths)
	{
		TSharedPtr<FBatchPresetEntry> Entry = MakeShared<FBatchPresetEntry>();
		Entry->Mode = EBatchPresetMode::Asset;
		Entry->PresetPath = FSoftObjectPath(PresetPath);
		Entry->Label = Entry->PresetPath.GetAssetName();
		PresetItems.Add(Entry);
	}

	// 恢复上次使用的预设
	SelectedPreset = PresetItems[0];
	const FSoftObjectPath& LastPresetPath = UBatchRenderQueueSettings::Get()->LastPresetAsset;
	if (!LastPresetPath.IsNull())
	{
		for (const TSharedPtr<FBatchPresetEntry>& Entry : PresetItems)
		{
			if (Entry->Mode == EBatchPresetMode::Asset && Entry->PresetPath == LastPresetPath)
			{
				SelectedPreset = Entry;
				break;
			}
		}
	}

	if (PresetComboBox.IsValid())
	{
		PresetComboBox->RefreshOptions();
		PresetComboBox->SetSelectedItem(SelectedPreset);
	}
}

FReply SBatchRenderQueuePanel::OnGenerateClicked()
{
	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();

	UMoviePipelineQueue* Queue = BatchRenderQueue::GetEditorQueue();
	if (!Queue)
	{
		SetStatus(TEXT("找不到影片渲染队列，请确认 Movie Render Pipeline 插件已启用"));
		return FReply::Handled();
	}

	if (!EnsureOutputRoot())
	{
		SetStatus(TEXT("请先选择输出根目录"));
		return FReply::Handled();
	}

	if (SequenceItems.Num() == 0)
	{
		RefreshSequenceList();
	}
	if (SequenceItems.Num() == 0)
	{
		SetStatus(TEXT("没有可用的关卡序列，请先刷新序列列表"));
		return FReply::Handled();
	}

	UMoviePipelinePrimaryConfig* Preset = ResolveSelectedPreset();
	const bool bCopyFromFirst = SelectedPreset.IsValid() && SelectedPreset->Mode == EBatchPresetMode::CopyFromFirst;
	if (SelectedPreset.IsValid() && SelectedPreset->Mode == EBatchPresetMode::Asset && !Preset)
	{
		SetStatus(TEXT("渲染预设加载失败，请重新选择预设"));
		return FReply::Handled();
	}

	if (Settings->bClearQueueBeforeGenerate)
	{
		Queue->DeleteAllJobs();
	}

	UMoviePipelineExecutorJob* FirstJob = nullptr;
	int32 CreatedCount = 0;
	int32 FailedCount = 0;

	for (const TSharedPtr<FBatchSequenceEntry>& Entry : SequenceItems)
	{
		if (!Entry.IsValid() || !Entry->bEnabled)
		{
			continue;
		}

		ULevelSequence* Sequence = Cast<ULevelSequence>(Entry->SequencePath.TryLoad());
		if (!Sequence)
		{
			++FailedCount;
			continue;
		}

		UMoviePipelineExecutorJob* Job = UMoviePipelineEditorBlueprintLibrary::CreateJobFromSequence(Queue, Sequence);
		if (!Job)
		{
			++FailedCount;
			continue;
		}

		if (Preset)
		{
			BatchRenderQueue::ApplyPreset(Job, Preset);
		}
		else if (bCopyFromFirst && FirstJob)
		{
			BatchRenderQueue::CopyConfiguration(FirstJob, Job);
		}
		else
		{
			UMoviePipelineEditorBlueprintLibrary::EnsureJobHasDefaultSettings(Job);
		}

		if (!FirstJob)
		{
			FirstJob = Job;
		}

		const FString SequenceName = BatchRenderQueue::GetJobSequenceName(Job);
		const FString OutputDirectory = BatchRenderQueue::BuildJobOutputDirectory(OutputRootDirectory, SequenceName, Settings->bCreatePerSequenceFolder);
		BatchRenderQueue::SetJobOutputDirectory(Job, OutputDirectory, /*bCreateFolder*/ true);

		++CreatedCount;
	}

	Settings->Save();

	FString Message = FString::Printf(TEXT("已生成 %d 个渲染任务，输出根目录：%s"), CreatedCount, *OutputRootDirectory);
	if (FailedCount > 0)
	{
		Message += FString::Printf(TEXT("（%d 个失败）"), FailedCount);
	}
	SetStatus(Message);
	Notify(Message);

	if (Settings->bOpenQueueAfterGenerate)
	{
		BatchRenderQueue::OpenQueueTab();
	}

	return FReply::Handled();
}

FReply SBatchRenderQueuePanel::OnApplyPresetClicked()
{
	UMoviePipelineQueue* Queue = BatchRenderQueue::GetEditorQueue();
	if (!Queue)
	{
		SetStatus(TEXT("找不到影片渲染队列"));
		return FReply::Handled();
	}

	const TArray<UMoviePipelineExecutorJob*> Jobs = Queue->GetJobs();
	if (Jobs.Num() == 0)
	{
		SetStatus(TEXT("渲染队列是空的，没有可套用预设的任务"));
		return FReply::Handled();
	}

	UMoviePipelinePrimaryConfig* Preset = ResolveSelectedPreset();
	const bool bCopyFromFirst = SelectedPreset.IsValid() && SelectedPreset->Mode == EBatchPresetMode::CopyFromFirst;
	if (SelectedPreset.IsValid() && SelectedPreset->Mode == EBatchPresetMode::Asset && !Preset)
	{
		SetStatus(TEXT("渲染预设加载失败，请重新选择预设"));
		return FReply::Handled();
	}

	// “不套用预设”对已有任务就是不做修改（避免把工程默认的 JPG 输出补到预设任务上）
	if (!Preset && !bCopyFromFirst)
	{
		SetStatus(TEXT("请先在上方选择一个渲染预设"));
		return FReply::Handled();
	}

	UMoviePipelineExecutorJob* FirstJob = Jobs[0];
	int32 AppliedCount = 0;

	for (UMoviePipelineExecutorJob* Job : Jobs)
	{
		if (!Job)
		{
			continue;
		}

		if (Preset)
		{
			BatchRenderQueue::ApplyPreset(Job, Preset);
			++AppliedCount;
		}
		else if (bCopyFromFirst)
		{
			if (BatchRenderQueue::CopyConfiguration(FirstJob, Job) || Job == FirstJob)
			{
				++AppliedCount;
			}
		}
	}

	const FString Message = FString::Printf(TEXT("已为 %d 个任务套用设置"), AppliedCount);
	SetStatus(Message);
	Notify(Message);

	return FReply::Handled();
}

FReply SBatchRenderQueuePanel::OnResetOutputDirsClicked()
{
	UMoviePipelineQueue* Queue = BatchRenderQueue::GetEditorQueue();
	if (!Queue)
	{
		SetStatus(TEXT("找不到影片渲染队列"));
		return FReply::Handled();
	}

	const TArray<UMoviePipelineExecutorJob*> Jobs = Queue->GetJobs();
	if (Jobs.Num() == 0)
	{
		SetStatus(TEXT("渲染队列是空的，没有可设置输出目录的任务"));
		return FReply::Handled();
	}

	if (!EnsureOutputRoot())
	{
		SetStatus(TEXT("请先选择输出根目录"));
		return FReply::Handled();
	}

	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();
	int32 ChangedCount = 0;

	for (UMoviePipelineExecutorJob* Job : Jobs)
	{
		if (!Job)
		{
			continue;
		}

		const FString SequenceName = BatchRenderQueue::GetJobSequenceName(Job);
		const FString OutputDirectory = BatchRenderQueue::BuildJobOutputDirectory(OutputRootDirectory, SequenceName, Settings->bCreatePerSequenceFolder);
		if (BatchRenderQueue::SetJobOutputDirectory(Job, OutputDirectory, /*bCreateFolder*/ true))
		{
			++ChangedCount;
		}
	}

	const FString Message = FString::Printf(TEXT("已重设 %d 个任务的输出目录，根目录：%s"), ChangedCount, *OutputRootDirectory);
	SetStatus(Message);
	Notify(Message);

	return FReply::Handled();
}

FReply SBatchRenderQueuePanel::OnClearQueueClicked()
{
	UMoviePipelineQueue* Queue = BatchRenderQueue::GetEditorQueue();
	if (!Queue)
	{
		SetStatus(TEXT("找不到影片渲染队列"));
		return FReply::Handled();
	}

	const int32 JobCount = Queue->GetJobs().Num();
	Queue->DeleteAllJobs();
	SetStatus(FString::Printf(TEXT("已清空渲染队列（删除 %d 个任务）"), JobCount));

	return FReply::Handled();
}

FReply SBatchRenderQueuePanel::OnBrowseOutputRootClicked()
{
	IDesktopPlatform* DesktopPlatform = FDesktopPlatformModule::Get();
	if (!DesktopPlatform)
	{
		return FReply::Handled();
	}

	FString PickedDirectory;
	if (DesktopPlatform->OpenDirectoryDialog(nullptr, TEXT("选择渲染输出根目录"), OutputRootDirectory, PickedDirectory))
	{
		OutputRootDirectory = PickedDirectory;
		GLastOutputRootDirectory = PickedDirectory;
	}

	return FReply::Handled();
}

FReply SBatchRenderQueuePanel::OnUseSelectedPathClicked()
{
	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
	TArray<FAssetData> SelectedAssets;
	ContentBrowserModule.Get().GetSelectedAssets(SelectedAssets);

	FString FoundPath;
	for (const FAssetData& AssetData : SelectedAssets)
	{
		UClass* AssetClass = AssetData.GetClass();
		if (AssetClass && AssetClass->IsChildOf(ULevelSequence::StaticClass()))
		{
			FoundPath = AssetData.PackagePath.ToString();
			break;
		}
	}
	if (FoundPath.IsEmpty() && SelectedAssets.Num() > 0)
	{
		FoundPath = SelectedAssets[0].PackagePath.ToString();
	}

	if (FoundPath.IsEmpty())
	{
		SetStatus(TEXT("内容浏览器里没有选中资产"));
		return FReply::Handled();
	}

	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();
	Settings->SequenceFolder = FoundPath;
	Settings->Save();

	SetStatus(FString::Printf(TEXT("已填入文件夹：%s"), *FoundPath));
	return FReply::Handled();
}

FReply SBatchRenderQueuePanel::OnOpenQueueClicked()
{
	BatchRenderQueue::OpenQueueTab();
	return FReply::Handled();
}

FText SBatchRenderQueuePanel::GetSequenceSummaryText() const
{
	int32 EnabledCount = 0;
	for (const TSharedPtr<FBatchSequenceEntry>& Entry : SequenceItems)
	{
		if (Entry.IsValid() && Entry->bEnabled)
		{
			++EnabledCount;
		}
	}

	return FText::FromString(FString::Printf(TEXT("共 %d 个序列，已勾选 %d 个"), SequenceItems.Num(), EnabledCount));
}

FText SBatchRenderQueuePanel::GetStatusText() const
{
	return FText::FromString(StatusMessage);
}

FText SBatchRenderQueuePanel::GetSelectedPresetLabel() const
{
	return FText::FromString(SelectedPreset.IsValid() ? SelectedPreset->Label : FString(TEXT("（不套用预设）")));
}

ECheckBoxState SBatchRenderQueuePanel::GetUseSelectionCheckState() const
{
	return UBatchRenderQueueSettings::Get()->bUseContentBrowserSelection ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

void SBatchRenderQueuePanel::OnUseSelectionCheckChanged(ECheckBoxState NewState)
{
	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();
	Settings->bUseContentBrowserSelection = (NewState == ECheckBoxState::Checked);
	Settings->Save();

	if (Settings->bUseContentBrowserSelection)
	{
		RefreshSequenceList();
	}
}

ECheckBoxState SBatchRenderQueuePanel::GetCreateFolderCheckState() const
{
	return UBatchRenderQueueSettings::Get()->bCreatePerSequenceFolder ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

void SBatchRenderQueuePanel::OnCreateFolderCheckChanged(ECheckBoxState NewState)
{
	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();
	Settings->bCreatePerSequenceFolder = (NewState == ECheckBoxState::Checked);
	Settings->Save();
}

ECheckBoxState SBatchRenderQueuePanel::GetClearQueueCheckState() const
{
	return UBatchRenderQueueSettings::Get()->bClearQueueBeforeGenerate ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

void SBatchRenderQueuePanel::OnClearQueueCheckChanged(ECheckBoxState NewState)
{
	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();
	Settings->bClearQueueBeforeGenerate = (NewState == ECheckBoxState::Checked);
	Settings->Save();
}

ECheckBoxState SBatchRenderQueuePanel::GetOpenAfterGenerateCheckState() const
{
	return UBatchRenderQueueSettings::Get()->bOpenQueueAfterGenerate ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

void SBatchRenderQueuePanel::OnOpenAfterGenerateCheckChanged(ECheckBoxState NewState)
{
	UBatchRenderQueueSettings* Settings = UBatchRenderQueueSettings::Get();
	Settings->bOpenQueueAfterGenerate = (NewState == ECheckBoxState::Checked);
	Settings->Save();
}

UMoviePipelinePrimaryConfig* SBatchRenderQueuePanel::ResolveSelectedPreset() const
{
	if (!SelectedPreset.IsValid() || SelectedPreset->Mode != EBatchPresetMode::Asset)
	{
		return nullptr;
	}

	return Cast<UMoviePipelinePrimaryConfig>(SelectedPreset->PresetPath.TryLoad());
}

bool SBatchRenderQueuePanel::EnsureOutputRoot()
{
	if (!OutputRootDirectory.IsEmpty())
	{
		return true;
	}

	OnBrowseOutputRootClicked();
	return !OutputRootDirectory.IsEmpty();
}

bool SBatchRenderQueuePanel::IsFolderTextBoxEnabled() const
{
	return !UBatchRenderQueueSettings::Get()->bUseContentBrowserSelection;
}

void SBatchRenderQueuePanel::SetStatus(const FString& InMessage)
{
	StatusMessage = InMessage;
}

void SBatchRenderQueuePanel::Notify(const FString& InMessage)
{
	FNotificationInfo Info(FText::FromString(InMessage));
	Info.ExpireDuration = 5.0f;
	FSlateNotificationManager::Get().AddNotification(Info);
}
