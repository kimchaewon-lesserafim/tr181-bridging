/****************************************************************************
**
** Copyright (c) 2021 SoftAtHome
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
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>
#include <amxd/amxd_object_event.h>

#include "bridging.h"
#include "bridging_utils.h"
#include "dm_bridging.h"

#include "test_dm_events_actions.h"

static amxd_dm_t dm;
static amxo_parser_t parser;
static const char* odl_defs = "../../odl/tr181-bridging_definition.odl";

static void handle_events(void) {
    printf("Handling events ");
    while(amxp_signal_read() == 0) {
        printf(".");
    }
    printf("\n");
}

int test_dm_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;

    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);

    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_check_management_port",
                                            AMXO_FUNC(_bridging_check_management_port)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_bridge_removed",
                                            AMXO_FUNC(_bridging_bridge_removed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_removed",
                                            AMXO_FUNC(_bridging_port_removed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_bridge_added",
                                            AMXO_FUNC(_bridging_bridge_added)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_bridge_changed",
                                            AMXO_FUNC(_bridging_bridge_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_added",
                                            AMXO_FUNC(_bridging_port_added)), 0);

    assert_int_equal(amxo_parser_parse_file(&parser, odl_defs, root_obj), 0);

    _bridge_main(AMXO_START, &dm, &parser);

    handle_events();

    return 0;
}

int test_dm_teardown(UNUSED void** state) {
    _bridge_main(AMXO_STOP, &dm, &parser);

    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);

    return 0;
}

void test_bridge_info_new(UNUSED void** state) {
    int retval = -1;
    bridge_info_t* bridge = NULL;

    retval = bridge_info_clean(&bridge);
    assert_int_equal(retval, amxd_status_ok);

    retval = bridge_info_new(NULL);
    assert_int_equal(retval, amxd_status_invalid_function_argument);

    retval = bridge_info_new(&bridge);
    assert_int_equal(retval, amxd_status_ok);
    assert_non_null(bridge);

    retval = bridge_info_clean(NULL);
    assert_int_equal(retval, amxd_status_ok);

    retval = bridge_info_clean(&bridge);
    assert_int_equal(retval, amxd_status_ok);
    assert_null(bridge);
}

void test_port_info_new(UNUSED void** state) {
    int retval = -1;
    port_info_t* port = NULL;

    retval = port_info_clean(&port);
    assert_int_equal(retval, amxd_status_ok);

    retval = port_info_new(NULL, NULL, "test");
    assert_int_equal(retval, amxd_status_invalid_function_argument);

    retval = port_info_new(&port, NULL, NULL);
    assert_int_equal(retval, amxd_status_invalid_function_argument);

    retval = port_info_new(&port, NULL, "test");
    assert_int_equal(retval, amxd_status_ok);
    assert_non_null(port);

    retval = port_info_clean(NULL);
    assert_int_equal(retval, amxd_status_ok);

    retval = port_info_clean(&port);
    assert_int_equal(retval, amxd_status_ok);
    assert_null(port);
}

void test_bridge_create(UNUSED void** state) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge");
    amxd_trans_add_inst(&trans, 0, "test_bridge");
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_port_create(UNUSED void** state) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port");
    amxd_trans_add_inst(&trans, 0, "test_port");
    amxd_trans_set_bool(&trans, "ManagementPort", true);
    amxd_trans_select_pathf(&trans, ".^");
    amxd_trans_add_inst(&trans, 0, "test_port2");
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_only_one_managementport_true(UNUSED void** state) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port.test_port2");
    amxd_trans_set_bool(&trans, "ManagementPort", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_invalid_value);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_bridge_change(UNUSED void** state) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge");
    amxd_trans_set_bool(&trans, "Enable", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_bridge_remove(UNUSED void** state) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge");
    amxd_trans_del_inst(&trans, 0, "test_bridge");
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_wrong_reasons(UNUSED void** state) {
    assert_int_equal(_bridging_bridge_removed(NULL, NULL, 99, NULL, NULL, NULL), amxd_status_invalid_action);
    assert_int_equal(_bridging_port_removed(NULL, NULL, 99, NULL, NULL, NULL), amxd_status_invalid_action);
    assert_int_equal(_bridging_check_management_port(NULL, NULL, 99, NULL, NULL, NULL), amxd_status_invalid_action);

}
