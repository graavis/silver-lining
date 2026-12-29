# SPDX-FileCopyrightText: 2026 Dāvis (graavis)
# SPDX-License-Identifier: AGPL-3.0-only
# On Windows, JUCE builds the tool that writes moduleinfo.json with the system's old character set, which turns "Dāvis" into "D?vis".
file(READ "${FILE}" text)
string(REPLACE "\"Vendor\": \"D?vis\"" "\"Vendor\": \"Dāvis\"" text "${text}")
if(NOT text MATCHES "\"Vendor\": \"Dāvis\"")
  message(FATAL_ERROR "No maker's name in ${FILE}")
endif()
file(WRITE "${FILE}" "${text}")
