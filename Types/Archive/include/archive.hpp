#pragma once

#include "GView.hpp"

#include <memory>
#include <bit7z/bit7zlibrary.hpp>
#include <bit7z/bitarchivereader.hpp>
#include <vector>
#include <string>

namespace GView::Type::Archive
{
    class ArchiveFile : public TypeInterface,
                        public View::ContainerViewer::EnumerateInterface,
                        public View::ContainerViewer::OpenItemInterface
    {
        std::unique_ptr<bit7z::Bit7zLibrary> library;
        std::unique_ptr<bit7z::BitArchiveReader> reader;

        uint32 currentItemIndex{0};

        static constexpr uint32 InvalidArchiveIndex = static_cast<uint32>(-1);

        struct ArchiveNode
        {
            std::string name;
            bool isDirectory{false};
            uint32 archiveIndex{InvalidArchiveIndex};
            std::vector<uint32> children;
        };

        std::vector<ArchiveNode> nodes;
        uint32 currentParentIndex{0};

        void BuildTree();

    public:
        bool Update();

        std::string_view GetTypeName() override
        {
            return "Archive";
        }

        void RunCommand(std::string_view) override
        {
        }

        bool BeginIteration(std::u16string_view path, AppCUI::Controls::TreeViewItem parent) override;
        bool PopulateItem(AppCUI::Controls::TreeViewItem item) override;
        void OnOpenItem(std::u16string_view path, AppCUI::Controls::TreeViewItem item) override;

        Reference<GView::Utils::SelectionZoneInterface> selectionZoneInterface;
        uint32 GetSelectionZonesCount() override
        {
            CHECK(selectionZoneInterface.IsValid(), 0, "");

            return selectionZoneInterface->GetSelectionZonesCount();
        }

        TypeInterface::SelectionZone GetSelectionZone(uint32 index) override
        {
            TypeInterface::SelectionZone empty{0, 0};
            CHECK(selectionZoneInterface.IsValid(), empty, "");
            CHECK(index < GetSelectionZonesCount(), empty, "");

            return selectionZoneInterface->GetSelectionZone(index);
        }

        bool UpdateKeys(KeyboardControlsInterface*) override
        {
            return true;
        }

        GView::Utils::JsonBuilderInterface* GetSmartAssistantContext(const std::string_view& prompt, std::string_view displayPrompt) override;
    };
}