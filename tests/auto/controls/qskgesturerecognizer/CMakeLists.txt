############################################################################
# QSkinny - Copyright (C) The authors
#           SPDX-License-Identifier: BSD-3-Clause
############################################################################

add_executable(tst_qskgesturerecognizer tst_qskgesturerecognizer.cpp)

target_link_libraries(tst_qskgesturerecognizer PRIVATE qskinny qsktestsupport Qt${QT_VERSION_MAJOR}::Test)

set_target_properties(tst_qskgesturerecognizer PROPERTIES FOLDER tests)

add_test(NAME tst_qskgesturerecognizer COMMAND tst_qskgesturerecognizer)
