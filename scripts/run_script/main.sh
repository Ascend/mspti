#!/bin/bash
# -------------------------------------------------------------------------
# This file is part of the MindStudio project.
# Copyright (c) 2025 Huawei Technologies Co.,Ltd.
#
# MindStudio is licensed under Mulan PSL v2.
# You can use this software according to the terms and conditions of the Mulan PSL v2.
# You may obtain a copy of Mulan PSL v2 at:
#
#          http://license.coscl.org.cn/MulanPSL2
#
# THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
# EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
# MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
# See the Mulan PSL v2 for more details.
# -------------------------------------------------------------------------
install_args_num=0
install_path_num=0
uninstall_flag=0

install_for_all_flag=0

function parse_script_args() {
    while true; do
        if [ "$3" = "" ]; then
            break
        fi
        case "$3" in
        --install-path=*)
            let "install_path_num+=1"
            install_path=${3#--install-path=}
            check_path ${install_path}
            install_path=$(readlink -f ${install_path})
            shift
            continue
            ;;
        --quiet)
            shift
            continue
            ;;
        --install)
            let "install_args_num+=1"
            shift
            continue
            ;;
        --uninstall)
            uninstall_flag=1
            shift
            continue
            ;;
        --install-for-all)
            install_for_all_flag=1
            shift
            continue
            ;;
        --check)
            exit 0
            ;;
        *)
            print ${LEVEL_ERROR} "Input option '$3' is invalid. Please try --help."
            exit 1
            ;;
        esac
    done
}

function check_args() {
    if [ ${install_args_num} -ne 0 ] && [ ${uninstall_flag} -eq 1 ]; then
        print ${LEVEL_ERROR} "Input option is invalid. Please try --help."
        exit 1
    fi
    if [ ${install_args_num} -eq 0 ] && [ ${uninstall_flag} -eq 0 ]; then
        print ${LEVEL_ERROR} "Input option is invalid. Please try --help."
        exit 1
    fi
    if [ ${install_path_num} -gt 1 ]; then
        print ${LEVEL_ERROR} "Do not input --install-path many times. Please try --help."
        exit 1
    fi
    check_path ${install_path}
}

function execute_run() {
    if [ ${uninstall_flag} -eq 1 ]; then
        bash uninstall.sh ${install_path}
        if [ $? -ne 0 ]; then
            print ${LEVEL_ERROR} "${MSPTI_RUN_NAME} package uninstall failed."
            exit 1
        fi
        print ${LEVEL_INFO} "${MSPTI_RUN_NAME} package uninstall success."
    elif [ ${install_args_num} -gt 0 ]; then
        bash install.sh ${install_path} ${install_for_all_flag}
        if [ $? -ne 0 ]; then
            print ${LEVEL_ERROR} "${MSPTI_RUN_NAME} package install failed."
            exit 1
        fi
        print ${LEVEL_INFO} "${MSPTI_RUN_NAME} package install success."
    fi

}

function get_default_install_path() {
    if [ -n "${ASCEND_HOME_PATH}" ]; then
        if [ -d "${ASCEND_HOME_PATH}" ] && [ -f "${ASCEND_HOME_PATH}/${CANN_UNINSTALL_SCRIPT}" ]; then
            echo "${ASCEND_HOME_PATH}"
            return
        fi
        print ${LEVEL_WARNING} "'${ASCEND_HOME_PATH}' specified by ASCEND_HOME_PATH is not a valid CANN installation directory, use the default install path." >&2
    fi
    if [ "$UID" = "0" ]; then
        echo "/usr/local/Ascend/cann"
    else
        echo "${HOME}/Ascend/cann"
    fi
}

# use utils function and constant
source utils.sh
#0, this footnote path;1, path for executing run;2, parents' dir for run package;3, run params
parse_script_args $*
if [ -z "${install_path}" ]; then
    install_path=$(get_default_install_path)
fi
check_args
execute_run
