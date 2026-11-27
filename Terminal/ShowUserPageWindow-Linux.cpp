#include "ShowUserPageWindow.h"

namespace term
{
// eacp has no web view on Linux, so ShowUserServer answers every page as
// closed without making one of these.
bool isAbleToShowPages()
{
    return false;
}

struct ShowUserPageWindow::Native
{
};

ShowUserPageWindow::ShowUserPageWindow(const ShowUserPage&) {}

ShowUserPageWindow::~ShowUserPageWindow() = default;

void ShowUserPageWindow::hide() {}
} // namespace term
