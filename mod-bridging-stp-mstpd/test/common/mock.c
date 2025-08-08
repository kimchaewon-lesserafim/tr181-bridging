/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/

#include "mock.h"

#include <setjmp.h>
#include <cmocka.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <amxc/amxc_macros.h>
#include <amxut/amxut_bus.h>

static bool mstpd_avail = false;

void set_mstpd_available(bool val) {
    mstpd_avail = val;
}

FILE* __real_fopen(const char* pathname, const char* mode);
int __real_fclose(FILE* stream);

int __wrap_fprintf(FILE* stream, const char* format, ...) {
    assert_non_null(stream);
    assert_non_null(format);
    return 0;
}

char* __wrap_fgets(char* str, int n, FILE* stream) {
    assert_non_null(str);
    assert_non_null(stream);
    assert_int_not_equal(n, 0);

    str[0] = 42;
    str[1] = '\0';

    return str;
}

FILE* __wrap_fopen(const char* pathname, const char* mode) {
    assert_non_null(pathname);
    assert_non_null(mode);

    return __real_fopen("/dev/null", mode);
}

int __wrap_fclose(FILE* stream) {
    int ret = 0;

    assert_non_null(stream);
    ret = __real_fclose(stream);

    return ret;
}

amxb_bus_ctx_t* __wrap_amxb_be_who_has(const char* object) {
    if(!mstpd_avail) {
        return NULL;
    }
    (void) object;
    return amxut_bus_ctx();
}

static void mstpctl(void) {
    function_called();
}

int __wrap_amxp_subproc_start_wait(UNUSED amxp_subproc_t* subproc, UNUSED int timeout_msec, UNUSED char* cmd, ...) {
    if(strcmp(cmd, "mstpctl") == 0) {
        mstpctl();
    }

    return 0;
}
