/*
 Copyright (c) 2020 Intel Corporation

 Licensed under the Apache License, Version 2.0 (the "License");
 you may not use this file except in compliance with the License.
 You may obtain a copy of the License at

      http:www.apache.org/licenses/LICENSE-2.0

 Unless required by applicable law or agreed to in writing, software
 distributed under the License is distributed on an "AS IS" BASIS,
 WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 See the License for the specific language governing permissions and
 limitations under the License.
*/

#include "bootvalidflag.hpp"
#include "config.hpp"
#include "host_interface.hpp"
#include "manager.hpp"
#ifdef BIOS_PASSWORD_PAM
#include "password_pam.hpp"
#else
#include "password.hpp"
#endif
#include "secureboot.hpp"

#include <boost/asio.hpp>
#include <phosphor-logging/lg2.hpp>
#include <sdbusplus/asio/connection.hpp>
#include <sdbusplus/asio/object_server.hpp>

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <functional>

PHOSPHOR_LOG2_USING;

int main(int argc, char** argv)
try
{
    std::string persistPath = BIOS_PERSIST_PATH;
    if (argc >= 2)
    {
        persistPath = argv[1];
        info("Using temporary path {PATH}", "PATH", persistPath);
    }

    boost::asio::io_context io;
    auto systemBus = std::make_shared<sdbusplus::asio::connection>(io);

    systemBus->request_name(bios_config::service);
    sdbusplus::asio::object_server objectServer(systemBus);

    /**
     * Manager class is responsible for handling methods and signals under
     * the following object path and interface.
     *
     * Object path : /xyz/openbmc_project/bios_config/manager
     * Interface : xyz.openbmc_project.BIOSConfig.Manager
     */
    bios_config::Manager manager(objectServer, systemBus, persistPath);

    /**
     * Password class is responsible for handling methods and signals under
     * the following object path and interface.
     *
     * Object path : /xyz/openbmc_project/bios_config/password
     * Interface : xyz.openbmc_project.BIOSConfig.Password
     */
    bios_config_pwd::Password password(objectServer, systemBus, persistPath);
#ifdef BIOS_PASSWORD_PAM
    bios_config_pwd::deserializePasswordState(
        std::filesystem::path(persistPath) / bios_config_pwd::passwordStateFile,
        password);
#endif

    bios_config_valid::BootValidFlag bootValifFlag(systemBus, io);

    bios_config::HostInterface hostInterface(
        systemBus,
        std::bind_front(bios_config::rearmCredentialBootstrap,
                        std::ref(manager)),
        std::bind_front(bios_config::redfishHostInterfaceSettingOf,
                        std::ref(manager)));
#ifdef ENABLE_BIOS_SECUREBOOT
    /**
     * SecureBoot class is responsible for handling methods and signals under
     * the following object path and interface.
     *
     * Object path : /xyz/openbmc_project/bios_config/secure_boot
     * Interface : xyz.openbmc_project.BIOSConfig.SecureBoot
     */
    bios_config::SecureBoot secureboot(objectServer, systemBus, persistPath);
#endif

    io.run();
    return 0;
}
catch (const std::exception& e)
{
    error("Unhandled exception: {ERROR}", "ERROR", e.what());
    return EXIT_FAILURE;
}
