/*
 * Custom Deskflow -- file drag from another computer onto the Mac
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace deskflow::gui {

//! Starts a drag of \p paths under the cursor while the left button is held, on the main thread
/*!
The files may not exist yet: the core holds the drop back until they do. Runs in the app, not the
core: the core is a background process, whose windows get no clicks. Call from any thread.
*/
//! \p pressNumber: the event number of the real press, which the press made here takes so that
//! the real release (paired to its press by that number) ends the drag
void startMacFileDrag(const std::vector<std::string> &paths, int64_t pressNumber);

} // namespace deskflow::gui
