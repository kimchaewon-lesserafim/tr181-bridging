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
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include <string.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>
#include <amxd/amxd_object_event.h>
#include <amxb/amxb_register.h>

#include "bridging.h"
#include "bridging_utils.h"

#include "dm_bridging_bridge.h"
#include "dm_bridging_port.h"
#include "dm_bridging_vlan.h"

#include "../common/mock.h"
#include "test_dm_events_actions.h"

static amxd_dm_t dm;
static amxo_parser_t parser;
static amxb_bus_ctx_t* bus_ctx = NULL;

static const char* odl_config = "mock.odl";
static const char* odl_defs = "../../odl/tr181-bridging_definition.odl";
static const char* odl_defaults = "mock_defaults.odl";
static const char* odl_mock_netdev = "mock_netdev_dm.odl";

static void handle_events(void) {
    while(amxp_signal_read() == 0) {
    }
}

int test_dm_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;

    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);

    test_register_dummy_be();

    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_check_management_port",
                                            AMXO_FUNC(_bridging_check_management_port)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_bridge_added",
                                            AMXO_FUNC(_bridging_bridge_added)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_bridge_changed",
                                            AMXO_FUNC(_bridging_bridge_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_bridge_removed",
                                            AMXO_FUNC(_bridging_bridge_removed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_managementport_changed",
                                            AMXO_FUNC(_bridging_managementport_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_added",
                                            AMXO_FUNC(_bridging_port_added)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_changed",
                                            AMXO_FUNC(_bridging_port_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_removed",
                                            AMXO_FUNC(_bridging_port_removed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_deleted",
                                            AMXO_FUNC(_bridging_port_deleted)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "lastchange_on_read",
                                            AMXO_FUNC(_lastchange_on_read)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "check_is_empty_or_in",
                                            AMXO_FUNC(_check_is_empty_or_in)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "check_max_bridge_entries",
                                            AMXO_FUNC(_check_max_bridge_entries)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "check_max_qbridge_entries",
                                            AMXO_FUNC(_check_max_qbridge_entries)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "check_max_dbridge_entries",
                                            AMXO_FUNC(_check_max_dbridge_entries)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "check_max_std_entries",
                                            AMXO_FUNC(_check_max_std_entries)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_type_changed",
                                            AMXO_FUNC(_bridging_port_type_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_default_priority_changed",
                                            AMXO_FUNC(_bridging_port_default_priority_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_port_not_implemented",
                                            AMXO_FUNC(_bridging_port_not_implemented)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_vlanport_added",
                                            AMXO_FUNC(_bridging_vlanport_added)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_vlanport_enable_changed",
                                            AMXO_FUNC(_bridging_vlanport_enable_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_vlanport_changed",
                                            AMXO_FUNC(_bridging_vlanport_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_vlanport_renamed",
                                            AMXO_FUNC(_bridging_vlanport_renamed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_vlan_deleted",
                                            AMXO_FUNC(_bridging_vlan_deleted)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "bridging_vlan_id_changed",
                                            AMXO_FUNC(_bridging_vlan_id_changed)), 0);

    assert_int_equal(amxo_parser_parse_file(&parser, odl_config, root_obj), 0);
    assert_int_equal(amxo_parser_parse_file(&parser, odl_defs, root_obj), 0);
    assert_int_equal(amxo_parser_parse_file(&parser, odl_defaults, root_obj), 0);
    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_netdev, root_obj), 0);

    // Create dummy/fake bus connections
    assert_int_equal(amxb_connect(&bus_ctx, "dummy:/tmp/dummy.sock"), 0);
    amxo_connection_add(&parser, amxb_get_fd(bus_ctx), connection_read, "dummy:/tmp/dummy.sock", AMXO_BUS, bus_ctx);
    // Register data model
    amxb_register(bus_ctx, &dm);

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

void test_bridge_create(UNUSED void** state) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge");
    amxd_trans_add_inst(&trans, 0, "test_bridge");
    amxd_trans_select_pathf(&trans, ".^");
    amxd_trans_add_inst(&trans, 0, "test_bridge_enabled");
    amxd_trans_set_bool(&trans, "Enable", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_port_create(UNUSED void** state) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port");
    amxd_trans_add_inst(&trans, 0, "ETH0");
    amxd_trans_set_cstring_t(&trans, "Name", "eth0");
    amxd_trans_set_bool(&trans, "Enable", true);
    amxd_trans_set_bool(&trans, "ManagementPort", true);
    amxd_trans_select_pathf(&trans, ".^");
    amxd_trans_add_inst(&trans, 0, "bridge");
    amxd_trans_set_cstring_t(&trans, "Name", "br-lan");
    amxd_trans_set_bool(&trans, "Enable", true);
    amxd_trans_select_pathf(&trans, ".^");
    amxd_trans_add_inst(&trans, 0, "no_netdev_link");
    amxd_trans_set_cstring_t(&trans, "Name", "fake");
    amxd_trans_select_pathf(&trans, ".^");
    amxd_trans_add_inst(&trans, 0, "test_no_name");
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_managementport(UNUSED void** state) {
    amxd_trans_t trans;

    // should not be allowed since ETH0 is the management port
    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port.bridge");
    amxd_trans_set_bool(&trans, "ManagementPort", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_invalid_value);
    amxd_trans_clean(&trans);
    handle_events();

    // Remove management port attribute for ETH0
    // should also cover the port change case for Management port to false
    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port.ETH0");
    amxd_trans_set_bool(&trans, "ManagementPort", false);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();

    // BRIDGE can now become the management port
    // should also cover the port change case for Management port to true
    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port.bridge");
    amxd_trans_set_bool(&trans, "ManagementPort", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_bridge_change(UNUSED void** state) {
    amxd_trans_t trans;
    amxd_object_t* obj = NULL;

    obj = amxd_dm_findf(&dm, "Bridging.Bridge.test_bridge");
    assert_int_equal(amxd_object_get_value(bool, obj, "Enable", NULL), 0);

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge");
    amxd_trans_set_bool(&trans, "Enable", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_bridge_status(UNUSED void** state) {
    amxd_trans_t trans;
    amxd_object_t* obj = NULL;
    char* bridge_status = NULL;

    obj = amxd_dm_findf(&dm, "Bridging.Bridge.test_bridge");
    assert_int_equal(amxd_object_get_value(bool, obj, "Enable", NULL), 1);
    bridge_status = amxd_object_get_value(cstring_t, obj, "Status", NULL);
    assert_string_equal(bridge_status, "Enabled");
    free(bridge_status);

    // The management port needs to be enabled for the bridge to be Enabled
    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port.[ManagementPort == true]");
    amxd_trans_set_bool(&trans, "Enable", false);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();

    bridge_status = amxd_object_get_value(cstring_t, obj, "Status", NULL);
    assert_string_equal(bridge_status, "Error");
    free(bridge_status);

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port.[ManagementPort == true]");
    amxd_trans_set_bool(&trans, "Enable", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();

    bridge_status = amxd_object_get_value(cstring_t, obj, "Status", NULL);
    assert_string_equal(bridge_status, "Enabled");
    free(bridge_status);

    // if the bridge is disabled the Status should go to disabled
    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge");
    amxd_trans_set_bool(&trans, "Enable", false);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();

    bridge_status = amxd_object_get_value(cstring_t, obj, "Status", NULL);
    assert_string_equal(bridge_status, "Disabled");
    free(bridge_status);
}

void test_port_status(UNUSED void** state) {
    amxd_trans_t trans;
    amxd_object_t* obj = NULL;

    obj = amxd_dm_findf(&dm, "Bridging.Bridge.test_bridge.Port.ETH0.");

    char* intf_status = amxd_object_get_value(cstring_t, obj, "Status", NULL);
    assert_string_equal(intf_status, "Down");
    free(intf_status);

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "NetDev.Link.1.");
    amxd_trans_set_cstring_t(&trans, "State", "up");
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port.ETH0.");
    amxd_trans_set_bool(&trans, "Enable", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();

    // if the bridge is disabled the port Status will be down
    intf_status = amxd_object_get_value(cstring_t, obj, "Status", NULL);
    assert_string_equal(intf_status, "Down");
    free(intf_status);

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge");
    amxd_trans_set_bool(&trans, "Enable", true);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();

    intf_status = amxd_object_get_value(cstring_t, obj, "Status", NULL);
    // this test is temporary disabled
    //assert_string_equal(intf_status, "Up");
    free(intf_status);

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "NetDev.Link.1.");
    amxd_trans_set_cstring_t(&trans, "State", "down");
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();

    intf_status = amxd_object_get_value(cstring_t, obj, "Status", NULL);
    assert_string_equal(intf_status, "Down");
    free(intf_status);

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port.ETH0.");
    amxd_trans_set_bool(&trans, "Enable", false);
    assert_int_equal(amxd_trans_apply(&trans, &dm), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_port_remove(UNUSED void** state) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "Bridging.Bridge.test_bridge.Port");
    amxd_trans_del_inst(&trans, 0, "bridge");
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
    assert_int_equal(_lastchange_on_read(NULL, NULL, 99, NULL, NULL, NULL), amxd_status_invalid_action);
}
