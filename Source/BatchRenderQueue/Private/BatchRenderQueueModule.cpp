#include "BatchRenderQueueModule.h"

#include "BatchRenderQueueSettings.h"
#include "Framework/Docking/TabManager.h"
#include "SBatchRenderQueuePanel.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "BatchRenderQueueModule"

static const FName BatchRenderQueueTabName(TEXT("BatchRenderQueuePanel"));

void FBatchRenderQueueModule::StartupModule()
{
	// 提前加载一次配置，保证面板读到的是上次保存的设置
	UBatchRenderQueueSettings::Get();

	FGlobalTabmanager::Get()
		->RegisterNomadTabSpawner(BatchRenderQueueTabName, FOnSpawnTab::CreateRaw(this, &FBatchRenderQueueModule::SpawnPanelTab))
		.SetDisplayName(LOCTEXT("TabTitle", "批量渲染助手"))
		.SetTooltipText(LOCTEXT("TabTooltip", "批量把关卡序列加入影片渲染队列，套用预设并设置输出目录"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FBatchRenderQueueModule::RegisterMenus));
}

void FBatchRenderQueueModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(BatchRenderQueueTabName);
}

void FBatchRenderQueueModule::OpenPanel()
{
	FGlobalTabmanager::Get()->TryInvokeTab(BatchRenderQueueTabName);
}

TSharedRef<SDockTab> FBatchRenderQueueModule::SpawnPanelTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SBatchRenderQueuePanel)
		];
}

void FBatchRenderQueueModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	// 关卡编辑器 Tools 菜单
	if (UToolMenu* ToolsMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools"))
	{
		FToolMenuSection& Section = ToolsMenu->FindOrAddSection("BatchRenderQueue", LOCTEXT("SectionName", "批量渲染"));
		Section.AddMenuEntry(
			"BatchRenderQueue.Open",
			LOCTEXT("OpenMenuEntry", "批量渲染助手"),
			LOCTEXT("OpenMenuEntryTooltip", "批量把关卡序列加入影片渲染队列，套用预设并设置输出目录"),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateRaw(this, &FBatchRenderQueueModule::OpenPanel)));
	}

	// 关卡编辑器工具栏按钮
	if (UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.PlayToolBar"))
	{
		FToolMenuSection& Section = Toolbar->FindOrAddSection("BatchRenderQueue", LOCTEXT("SectionName", "批量渲染"));
		FToolMenuEntry Entry = FToolMenuEntry::InitToolBarButton(
			"BatchRenderQueue.Toolbar",
			FUIAction(FExecuteAction::CreateRaw(this, &FBatchRenderQueueModule::OpenPanel)),
			LOCTEXT("ToolbarButton", "批量渲染"),
			LOCTEXT("ToolbarButtonTooltip", "批量生成影片渲染队列任务"),
			FSlateIcon());
		Section.AddEntry(Entry);
	}
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FBatchRenderQueueModule, BatchRenderQueue)
