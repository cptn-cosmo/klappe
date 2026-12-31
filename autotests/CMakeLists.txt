# SPDX-License-Identifier: GPL-3.0-or-later

include(ECMAddTests)

ecm_add_tests(
    commandbuildertest.cpp
    capabilitiestest.cpp
    keydecodertest.cpp
    keystacktest.cpp
    recordertest.cpp
    LINK_LIBRARIES klappe_core Qt6::Test
)
