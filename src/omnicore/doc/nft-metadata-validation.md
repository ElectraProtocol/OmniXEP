# NFT metadata range validation and snapshot cleanup (OmniXEP 2.1.0)

## Consensus behavior

Type 201 metadata transactions must refer entirely to minted NFT IDs. `CMPNonFungibleTokensDB::HasNonFungibleTokenRange` checks ownership-index ranges in numeric token order, so an issuer may update a range split across multiple owners while a gap or unminted ID is rejected. The database helper checks again before writing metadata. The transaction returns `PKT_ERROR_NFT -32` for a missing range, with no metadata mutation.

The user selected enforcement from genesis if the layer is replayed. The user also confirmed that no affected transaction has occurred, because the public interface checks token existence and no transactions were made outside it. `DB_VERSION` remains 8 in `../omnicore.h`; the 2.1.0 upgrade keeps existing Omni layer databases and snapshots. No automatic reparse is introduced by this change. A future replay will apply the stricter rule to every block.

## Snapshot cleanup

`prune_state_files` now handles a snapshot filename whose hash has no block-index entry. Its diagnostic logging uses a sentinel height and does not dereference the missing index. The existing orphan-removal path then deletes the associated snapshot file. This is a node availability fix and does not change Layer 1 or Layer 2 transaction validity.

## Version and peers

Omni Core is 2.1.0; the embedded XEP client remains 1.0.5. Identified Omni peers below 2.1.0 are rejected by the existing user-agent check. Unidentified Layer 1 peers remain eligible. The user-agent identifier is unauthenticated, so every node must validate the updated rule locally. Backend and desktop bundles that run OmniXEP need the 2.1.0 daemon before they process replayed layer state.

## Local validation

An isolated wallet-disabled build of `omnixepd` and `test/test_omnicore` passed. Focused suites: NFT DB (3 cases, 62 assertions), orphan snapshot cleanup (1, 3), NFT metadata transaction execution (1, 20), property-cost setup (3, 53), property-cost execution (6, 503), version (5, 29), and peer handshake (1, 40). The NFT tests cover pre-mint rejection, minted ranges across different owners, a gap in ownership ranges, and unchanged metadata after an invalid request. The snapshot test creates an orphaned filename in a temporary data directory and verifies its removal without a crash. `git diff --check` passed on the final code diff.

Wallet-enabled mined-chain processing and restart with an existing version-8 Omni database were not exercised in this environment. No live service or real wallet data was changed.
