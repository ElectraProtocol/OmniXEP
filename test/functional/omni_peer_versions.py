#!/usr/bin/env python3
"""Selective Omni minimum version, preserving unidentified Layer 1 peers."""

from test_framework.messages import msg_version
from test_framework.mininode import MAGIC_BYTES, P2PInterface
from test_framework.test_framework import XepTestFramework


class OmniPeerVersionsTest(XepTestFramework):
    def set_test_params(self):
        self.num_nodes = 1
        self.setup_clean_chain = True
        # The Omni identity must remain advertised despite the old hiding option.
        # Whitelisting must not exempt an obsolete identified Omni peer.
        # The inherited framework writes xep.conf and uses Bitcoin regtest magic.
        MAGIC_BYTES["regtest"] = b"\xfa\xbf\xc5\xda"
        self.extra_args = [["-conf=xep.conf", "-regtest", "-connect=0", "-disablewallet", "-omniuseragent=0", "-whitelist=127.0.0.1"]]

    def run_test(self):
        node = self.nodes[0]
        assert "Omni:2.0.0" in node.getnetworkinfo()["subversion"]
        for agent in [
            b"/Satoshi:1.0.5/",  # XEP-Core style; no Omni identity.
            b"/Satoshi:1.0.5(Omni:2.0.0)/",
            b"/Satoshi:1.0.5(Omni:2.10.0; bitcore)/",
            b"/Satoshi:1.0.5(Omni:10.0.0)/",
        ]:
            peer = node.add_p2p_connection(P2PInterface(), send_version=False, wait_for_verack=False)
            version = msg_version()
            version.strSubVer = agent
            peer.send_message(version)
            peer.wait_for_verack()
            peer.sync_with_ping()
            assert peer.is_connected
            node.disconnect_p2ps()

        for agent in [
            b"/Satoshi:1.0.5(Omni:1.0.2)/",
            b"/Satoshi:1.0.5(Omni:1.99.99)/",
            b"/Satoshi:1.0.5(Omni:2.0)/",
            b"/Satoshi:1.0.5(Omni:2.0.0evil)/",
            b"/Satoshi:1.0.5(Omni:4294967296.0.0)/",
            b"/Satoshi:1.0.5(Omni:2.0.0; Omni:1.0.2)/",
        ]:
            peer = node.add_p2p_connection(P2PInterface(), send_version=False, wait_for_verack=False)
            version = msg_version()
            version.strSubVer = agent
            with node.assert_debug_log(["advertises an obsolete or invalid Omni version"]):
                peer.send_message(version)
                peer.wait_for_disconnect()
            assert "verack" not in peer.last_message
            node.disconnect_p2ps()


if __name__ == '__main__':
    OmniPeerVersionsTest().main()
