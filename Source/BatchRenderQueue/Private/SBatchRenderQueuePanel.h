#pragma once

#include "CoreMinimal.h"
#include "BatchRenderQueueLibrary.h"
#include "Types/SlateEnums.h"
#include "Widgets/SCompoundWidget.h"

class ITableRow;
class STableViewBase;
class SEditableTextBox;
class UMoviePipelinePrimaryConfig;
template <typename ItemType> class SListView;
template <typename OptionType> class SComboBox;

/**
 * 批量渲染助手面板
 */
class SBatchRenderQueuePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBatchRenderQueuePanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	// 列表
	TSharedRef<ITableRow> OnGenerateSequenceRow(TSharedPtr<FBatchSequenceEntry> Item, const TSharedRef<STableViewBase>& OwnerTable);
	TSharedRef<SWidget> OnGeneratePresetWidget(TSharedPtr<FBatchPresetEntry> Item);
	void OnPresetSelectionChanged(TSharedPtr<FBatchPresetEntry> Item, ESelectInfo::Type SelectInfo);

	void RefreshSequenceList();
	void RefreshPresetList();

	// 按钮
	FReply OnGenerateClicked();
	FReply OnApplyPresetClicked();
	FReply OnResetOutputDirsClicked();
	FReply OnClearQueueClicked();
	FReply OnBrowseOutputRootClicked();
	FReply OnUseSelectedPathClicked();
	FReply OnOpenQueueClicked();

	// 状态显示
	FText GetSequenceSummaryText() const;
	FText GetStatusText() const;
	FText GetSelectedPresetLabel() const;

	// 复选框
	ECheckBoxState GetUseSelectionCheckState() const;
	void OnUseSelectionCheckChanged(ECheckBoxState NewState);
	ECheckBoxState GetCreateFolderCheckState() const;
	void OnCreateFolderCheckChanged(ECheckBoxState NewState);
	ECheckBoxState GetClearQueueCheckState() const;
	void OnClearQueueCheckChanged(ECheckBoxState NewState);
	ECheckBoxState GetOpenAfterGenerateCheckState() const;
	void OnOpenAfterGenerateCheckChanged(ECheckBoxState NewState);

	// 辅助
	UMoviePipelinePrimaryConfig* ResolveSelectedPreset() const;
	bool EnsureOutputRoot();
	bool IsFolderTextBoxEnabled() const;
	void SetStatus(const FString& InMessage);
	void Notify(const FString& InMessage);

private:
	TArray<TSharedPtr<FBatchSequenceEntry>> SequenceItems;
	TSharedPtr<SListView<TSharedPtr<FBatchSequenceEntry>>> SequenceListView;

	TArray<TSharedPtr<FBatchPresetEntry>> PresetItems;
	TSharedPtr<SComboBox<TSharedPtr<FBatchPresetEntry>>> PresetComboBox;
	TSharedPtr<FBatchPresetEntry> SelectedPreset;

	/** 输出根目录：按需求每次启动都需要重新选 */
	FString OutputRootDirectory;

	FString StatusMessage;
};
