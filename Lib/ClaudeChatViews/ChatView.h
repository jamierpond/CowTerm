#pragma once

#include "ClaudeViewStyle.h"

#include <ClaudeSessions/ChatLayout.h>
#include <ClaudeSessions/SessionDirectory.h>

#include <Multiplexer/TextSelection.h>

#include <eacp/UI/UI.h>

#include <functional>
#include <optional>
#include <set>
#include <string>

namespace term::claude
{
// One session's conversation, read-only: prompts and replies wrapped to the
// width, thinking and tool calls folded to a line each until tapped, a tool
// call waiting on a permission marked "waiting on you", and a banner saying so
// above the bottom edge. It follows the end of the chat as it grows unless
// scrolled up. A session in a CowTerm pane gets a Terminal button.
//
// The footer is where the next slice's prompt box and approve and deny
// buttons go; today it holds the waiting banner only.
class ChatView final : public eacp::UI::Component
{
public:
    explicit ChatView(const AppConfig& configToUse);

    // Nullopt: the session has gone from its machine's list.
    void setChat(const std::optional<WatchedChat>& chatToShow, std::int64_t nowMilliseconds);

    // Starts at the end of the conversation, with everything folded.
    void showFromTheEnd();

    std::string getSelectedText() const;

    void paint(eacp::UI::Graphics& g) override;
    void resized() override;
    bool keyDown(const eacp::UI::KeyEvent& event) override;
    void mouseUp(const eacp::UI::MouseEvent& event) override;

    // Back to the session list.
    eacp::Callback onBack = [] {};

    // The session's pane, for a session in one of CowTerm's panes.
    eacp::Callback onShowTerminal = [] {};

    // Unset, URLs are plain text.
    std::function<void(const std::string& url)> onOpenLink;

private:
    // Where a drag's selection is: one field of one block.
    struct SelectionPlace
    {
        std::size_t blockIndex = 0;
        ChatTextField field = ChatTextField::None;
        std::size_t byteIndex = 0;
    };

    class Conversation final : public eacp::UI::Component
    {
    public:
        explicit Conversation(ChatView& ownerToUse);

        void paint(eacp::UI::Graphics& g) override;
        void mouseDown(const eacp::UI::MouseEvent& event) override;
        void mouseDrag(const eacp::UI::MouseEvent& event) override;
        void mouseUp(const eacp::UI::MouseEvent& event) override;

    private:
        void paintBlock(eacp::UI::Graphics& g, std::size_t blockIndex) const;
        void paintLine(eacp::UI::Graphics& g, std::size_t blockIndex, std::size_t lineIndex, float top) const;
        void paintSelectionOnLine(eacp::UI::Graphics& g,
                                  const ChatBlock& block,
                                  const ChatLine& line,
                                  float top) const;
        void paintLinkPiece(eacp::UI::Graphics& g, const std::string& piece, eacp::UI::Point start) const;
        eacp::Graphics::Color chooseLineColour(const ChatBlock& block, const ChatLine& line) const;
        const eacp::UI::Font& chooseLineFont(const ChatLine& line) const;
        std::optional<SelectionPlace> findPlaceAt(eacp::UI::Point position) const;
        std::optional<std::string> findLinkAt(eacp::UI::Point position) const;

        ChatView& owner;
    };

    bool hasSelection() const;
    bool isSelectionIn(std::size_t blockIndex, ChatTextField field) const;
    bool hasConversationToShow() const;
    std::string describeMissingConversation() const;
    float calculateHeaderHeight() const;
    float calculateFooterHeight() const;
    void layOutConversation();
    void findLinksOnLines();
    bool isFollowingTheEnd() const;
    void scrollToTheEnd();
    void toggleFolding(std::size_t blockIndex);
    void copySelection() const;
    bool hasTerminal() const;
    std::string describeWaitingBanner() const;
    std::vector<std::string> wrapWaitingBanner() const;
    void paintHeader(eacp::UI::Graphics& g) const;
    void paintFooter(eacp::UI::Graphics& g) const;
    void paintButton(eacp::UI::Graphics& g, eacp::UI::Rect bounds, const std::string& caption) const;
    TextWidthMeasurer createMeasurer(const eacp::UI::Font& font) const;

    const AppConfig& config;
    ClaudeViewStyle style;
    std::optional<WatchedChat> watched;
    std::string ageText;
    std::set<std::string> unfoldedEntryIds;
    ChatLayout layout;
    mutable CodepointWidthCache bodyWidths {*this, style.bodyFont};
    mutable CodepointWidthCache detailWidths {*this, style.detailFont};

    // For each block, the URLs each of its lines shows, as bytes of the line.
    std::vector<std::vector<std::vector<ByteSpan>>> linksOnLines;
    std::optional<SelectionPlace> selectionAnchor;
    std::optional<SelectionPlace> selectionFocus;
    eacp::UI::Rect backButton;
    eacp::UI::Rect terminalButton;
    eacp::UI::Viewport viewport;
    Conversation conversation {*this};
};
} // namespace term::claude
