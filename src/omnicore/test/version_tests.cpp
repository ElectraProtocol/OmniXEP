#include <omnicore/version.h>

#include <config/xep-config.h>
#include <test/util/setup_common.h>
#include <net.h>
#include <net_processing.h>
#include <protocol.h>
#include <util/time.h>

#include <boost/test/unit_test.hpp>

#include <string>

BOOST_FIXTURE_TEST_SUITE(omnicore_version_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(version_comparison)
{
    BOOST_CHECK(OMNICORE_VERSION >= 80000000); // Omni Core v0.8.0
}

/**
 * The following tests are very unhandy, because any version bump
 * breaks the tests.
 *
 * TODO: might be removed completely.
 */

BOOST_AUTO_TEST_CASE(version_string)
{
    BOOST_CHECK_EQUAL(OmniCoreVersion(), "2.1.0");
    BOOST_CHECK_EQUAL(XepCoreVersion(), "1.0.5");
}

BOOST_AUTO_TEST_CASE(version_number)
{
    BOOST_CHECK_EQUAL(OMNICORE_VERSION, 200010000000LL);
}

BOOST_AUTO_TEST_CASE(config_package_version)
{
    // the package version is used in the file names:
    BOOST_CHECK_EQUAL(PACKAGE_VERSION, "2.1.0");
}

BOOST_AUTO_TEST_CASE(omni_peer_minimum)
{
    for (const std::string& agent : {
            "", "/Satoshi:1.0.5/", "/Satoshi:1.0.5(Omni:2.1.0)/",
            "/Satoshi:1.0.5(Omni:2.1.0.1; bitcore)/", "Omni:2.10.0", "Omni:10.0.0"}) {
        BOOST_CHECK_MESSAGE(IsSupportedOmniPeer(agent), agent);
    }
    for (const std::string& agent : {
            "Omni:2.0.0", "Omni:2.0.99", "Omni:1.0.2", "Omni:1.99.99", "Omni:", "Omni:2", "Omni:2.0", "Omni:2.1.0.",
            "Omni:2.1.0.0.", "Omni:2.1.0.0.1", "Omni:2.1.0evil", "Omni:-2.1.0",
            "Omni:4294967296.0.0", "Omni:2.99999999999999999999999999.0",
            "/Satoshi:1.0.5(Omni:2.1.0; Omni:1.0.2)/", "Omni:2.1.0; Omni:2.1.0"}) {
        BOOST_CHECK_MESSAGE(!IsSupportedOmniPeer(agent), agent);
    }
    BOOST_CHECK(!IsSupportedOmniPeer(std::string(257, 'x')));
    BOOST_CHECK(!IsSupportedOmniPeer(std::string("Omni:2.1.0\0", 11)));
}


BOOST_AUTO_TEST_SUITE_END()

BOOST_FIXTURE_TEST_SUITE(omnicore_peer_handshake_tests, RegTestingSetup)

BOOST_AUTO_TEST_CASE(inbound_outbound_and_manual_connections)
{
    NodeId id = 10000;
    const ServiceFlags services = ServiceFlags(NODE_NETWORK | NODE_WITNESS);
    for (bool inbound : {false, true}) {
        for (bool manual : {false, true}) {
            for (const std::string& agent : {
                    "/Satoshi:1.0.5/", "/Satoshi:1.0.5(Omni:2.0.0)/", "/Satoshi:1.0.5(Omni:2.1.0)/",
                    "/Satoshi:1.0.5(Omni:1.0.2)/", "/Satoshi:1.0.5(Omni:2.0)/"}) {
                CNode node(id++, services, 0, INVALID_SOCKET, CAddress(), 0, 7, CAddress(), "", inbound);
                node.m_manual_connection = manual;
                m_node.peer_logic->InitializeNode(&node);
                // No socket thread drains the initial outbound VERSION in this fixture.
                node.fPauseSend = false;
                CDataStream data(SER_NETWORK, INIT_PROTO_VERSION);
                data << PROTOCOL_VERSION << uint64_t(services) << GetTime() << CAddress() << CAddress() << uint64_t(123) << agent << int(0) << true;
                CNetMessage message(std::move(data));
                message.m_command = NetMsgType::VERSION;
                message.m_valid_netmagic = true;
                message.m_valid_header = true;
                message.m_valid_checksum = true;
                message.m_message_size = message.m_recv.size();
                message.m_raw_message_size = message.m_message_size + CMessageHeader::HEADER_SIZE;
                node.nProcessQueueSize = message.m_raw_message_size;
                node.vProcessMsg.push_back(std::move(message));
                std::atomic<bool> interrupt{false};
                m_node.peer_logic->ProcessMessages(&node, interrupt);
                const bool supported = IsSupportedOmniPeer(agent);
                BOOST_CHECK_EQUAL(node.fDisconnect.load(), !supported);
                BOOST_CHECK_EQUAL(node.nVersion.load(), supported ? PROTOCOL_VERSION : 0);
                bool updateTime = false;
                m_node.peer_logic->FinalizeNode(node.GetId(), updateTime);
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()
