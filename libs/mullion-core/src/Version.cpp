// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/Version.h>

namespace MullionCore {

QString version()
{
    return QStringLiteral(MULLIONCORE_VERSION_STRING);
}

} // namespace MullionCore
