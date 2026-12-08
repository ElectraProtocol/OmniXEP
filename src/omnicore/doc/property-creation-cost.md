# Property creation cost and peer compatibility

The current 2.1.0 source also validates NFT metadata ranges and repairs snapshot cleanup. See [nft-metadata-validation.md](nft-metadata-validation.md). The sections below describe the original 2.0.0 property-cost implementation; the current identified Omni peer minimum is 2.1.0.

OmniXEP 2.0.0 implements a Layer 2 creation cost for transaction types 50 (fixed), 51 (crowdsale, all supported versions), and 54 (managed fungible or NFT collection). It applies to both property ecosystems. XEP Layer 1 consensus is unchanged.

## Consensus rule

`CConsensusParams::PROPERTY_COST_BLOCK` is the **last exempt block**, not the first affected block. Creation transactions in containing blocks strictly above it must include at least one individual output satisfying both conditions:

- `nValue >= 1000 * COIN`, equal to 100,000,000,000 atomic units;
- `scriptPubKey == a91422c2164bcaba40370fe0fc128008076e143c48d287`.

This is the P2SH script for the designated mainnet burn address `xBURNomniXEPXXXXXXXXXXXXXXXXbWWsD9`. Validation uses the script bytes directly on every network. Output position does not matter. Split payments cannot satisfy the threshold: 500 + 500 XEP fails; an individual 1,000 or 1,001 XEP output passes. Additional outputs are allowed. A payment in another transaction cannot qualify.

`PROPERTY_COST_BLOCK = std::numeric_limits<int>::max();` in each network constructor in `../rules.cpp` disables enforcement initially. Mainnet activation must be set in `CMainConsensusParams::CMainConsensusParams()`. There is no public-network command-line override or activation-transaction toggle. The gate compares heights directly and never adds one to the disabled maximum value.

The parser obtains payment evidence from the original transaction outputs and resets it for each transaction. Each creation handler checks this evidence before writing the property or changing balances or crowdsale state. Failure returns `PKT_ERROR_SP -51` (-40051), recorded through the existing invalid-transaction path and exposed as `invalidreason`. There is no property-ID allocation for an unpaid invalid creation.

Existing validation still applies even when payment is present. XEP outputs and network fees are not refunded if a transaction confirms but its Layer 2 creation is invalid. The new rule does not charge sends, later managed grants, NFT grants/transfers, or operations on properties created earlier. Confirmation height governs replay and reconfirmation; mempool arrival time, current tip and relay identity do not govern consensus validity.

## Wallet and raw transaction construction

`WalletTxBuilder` uses `AddPropertyCreationBurnOutput` after explicit recipient outputs have been assembled. For creation payloads, it adds a 1,000 XEP burn output and funds it in addition to the network fee when the current tip is at or above the finite last exempt height. This targets the next possible confirmation block. An existing individual qualifying output prevents an additional payment. Enforcement disabled at the maximum height adds no payment.

This covers `omni_sendissuancefixed`, `omni_sendissuancecrowdsale`, `omni_sendissuancemanaged`, and creation payloads submitted through `omni_sendrawtx`. Payload-only RPCs retain their wire format. External builders using raw transaction RPCs must explicitly add and fund the burn output before signing. Raw builders must preserve sender-input identification and change handling.

A transaction prepared below the boundary without payment can become invalid if it confirms above it. Builders cannot guarantee confirmation timing. Reconstruct such a transaction with the required output before sending after activation; do not assume an earlier broadcast exempts it. Wallets should disclose the burn payment separately from the network fee.

## Selective peer upgrade

The P2P protocol version and generic minimum remain unchanged. `IsSupportedOmniPeer` checks the existing `Omni:<version>` user-agent identity during `VERSION` handling, before acknowledging the handshake. Identified Omni releases below the current `MIN_OMNI_PEER_VERSION` (2.1.0) are disconnected on inbound, outbound and manual connections. Version components are compared numerically. Malformed, overflowing and duplicate Omni version advertisements are rejected. The input is bounded to the existing 256-byte user-agent limit.

Peers without an Omni identifier, including ordinary XEP-Core peers, remain eligible under existing Layer 1 rules. Peer advertisements are not authenticated; an older or modified peer can omit or fake its identity. Local Layer 2 validation remains authoritative, including when a creation is relayed through XEP-Core.

New OmniXEP builds always advertise their Omni version. The legacy `-omniuseragent` argument remains accepted but no longer hides it. `-uacomment` cannot supply an additional `Omni:` identity. No XEP-Core build or source change is required.

## Versions and rollout

Canonical Autotools versions are currently Omni 2.1.0 and embedded client 1.0.5 (`configure.ac`, with the Omni fallback in `../version.h`). The existing large numeric Omni version encoding uses `int64_t`; `omni_getinfo.omnicoreversion_int` is now 200010000000. Its JSON type remains an integer. This does not change activation/alert payload formats, whose version fields remain 32-bit; their pre-existing inability to represent the full large version encoding requires separate protocol work before using those fields for such version numbers.

Before setting a finite height, coordinate all Layer 2 validators, indexers and transaction builders, including bundled backend and desktop daemons. If the disabled-height build has already been distributed, increment the release and selective peer minimum for the release containing the finite height. The disabled build would otherwise still identify as supported while computing the old state. XEP-Core needs no update.

Older Omni nodes can continue computing different Layer 2 state on the same Layer 1 chain. Any node that has processed affected blocks under old rules needs a supported Layer 2 replay from before the boundary, and downstream indexes may need rebuilding. Source installation alone does not repair persisted state. No production reset, replay or deployment is part of this implementation.

## Validation and remaining release checks

`property_cost_tests.cpp` covers the burn script, individual-output threshold, wrong scripts/addresses, split payments, large output indexes, disabled heights, strict height boundaries, builder funding/no duplication, all creation types and supported crowdsale versions, both ecosystems, state unchanged on rejection, payment-evidence reset, exempt existing-property sends and NFT grants. It also exercises deterministic state replay and reconfirmation across a boundary with synthetic active-chain indexes. These replay tests do not replace a mined-chain reorganization and restart test.

`version_tests.cpp` covers numeric/invalid/duplicate peer advertisements and feeds serialized `VERSION` messages through the real handshake handler for inbound, outbound and manual connections, without sockets. `test/functional/omni_peer_versions.py` additionally exercises a live isolated daemon, including the deprecated hiding option and whitelisted peers. It explicitly selects the framework's generated configuration and OmniXEP regtest message magic.

Local validation on 2026-12-08 used an out-of-tree wallet-disabled build because Berkeley DB development headers are unavailable. The daemon and focused test executable built successfully. The focused suites passed. The full test build encountered pre-existing outdated `CheckProofOfWork` calls in `src/test/blockencodings_tests.cpp` and `blockfilter_index_tests.cpp`. The live functional run could not start its HTTP server because the environment disallows socket creation (`Operation not permitted`); live peer, mined-chain reorganization/restart and wallet-enabled end-to-end checks remain release prerequisites. Class B creation was not validated end to end: the existing legacy Exodus-marker handling does not recognize the encoded marker in the inspected regtest setup; no changes to that behavior are included.

Example commands for the focused check, after Autotools configuration with `--without-gui --disable-wallet --disable-bench --disable-zmq --without-miniupnpc --enable-tests`:

```sh
make -C src omnixepd test/test_omnicore \
  test_test_omnicore_OBJECTS='test/test_omnicore-main.o omnicore/test/test_test_omnicore-property_cost_tests.o omnicore/test/test_test_omnicore-version_tests.o'
src/test/test_omnicore \
  --run_test='omnicore_property_cost_tests,omnicore_property_cost_execution_tests,omnicore_version_tests,omnicore_peer_handshake_tests'
```

In an environment permitting isolated sockets, run the functional test with `XEPD` pointing at the built `omnixepd` and `--configfile` pointing at the generated `test/config.ini`. Supply a fresh temporary data directory. No real wallet data or running services are required.
