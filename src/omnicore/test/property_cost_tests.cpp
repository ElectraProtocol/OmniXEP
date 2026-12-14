#include <omnicore/createpayload.h>
#include <omnicore/dbspinfo.h>
#include <omnicore/encoding.h>
#include <omnicore/errors.h>
#include <omnicore/omnicore.h>
#include <omnicore/nftdb.h>
#include <omnicore/parsing.h>
#include <omnicore/rules.h>
#include <omnicore/sp.h>
#include <omnicore/tx.h>
#include <omnicore/wallettxbuilder.h>

#include <coins.h>
#include <key_io.h>
#include <primitives/transaction.h>
#include <script/standard.h>
#include <test/util/setup_common.h>
#include <util/system.h>
#include <validation.h>

#include <boost/test/unit_test.hpp>

#include <algorithm>
#include <limits>

using namespace mastercore;

extern void clear_all_state();

BOOST_FIXTURE_TEST_SUITE(omnicore_property_cost_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(burn_script_and_individual_output_threshold)
{
    BOOST_CHECK(PropertyCreationBurnScript() == GetScriptForDestination(DecodeDestination("xBURNomniXEPXXXXXXXXXXXXXXXXbWWsD9")));
    BOOST_CHECK_EQUAL(HexStr(PropertyCreationBurnScript()), "a91422c2164bcaba40370fe0fc128008076e143c48d287");
    CMutableTransaction tx;
    BOOST_CHECK(!HasPropertyCreationPayment(CTransaction(tx)));
    tx.vout.emplace_back(PROPERTY_CREATION_COST - 1, PropertyCreationBurnScript());
    BOOST_CHECK(!HasPropertyCreationPayment(CTransaction(tx)));
    tx.vout.emplace_back(1, PropertyCreationBurnScript());
    BOOST_CHECK(!HasPropertyCreationPayment(CTransaction(tx)));
    tx.vout.clear();
    tx.vout.emplace_back(PROPERTY_CREATION_COST, CScript() << OP_RETURN << ParseHex("22c2164bcaba40370fe0fc128008076e143c48d2"));
    BOOST_CHECK(!HasPropertyCreationPayment(CTransaction(tx)));
    tx.vout.emplace_back(PROPERTY_CREATION_COST, CScript() << OP_DUP << OP_HASH160 << ParseHex("22c2164bcaba40370fe0fc128008076e143c48d2") << OP_EQUALVERIFY << OP_CHECKSIG);
    BOOST_CHECK(!HasPropertyCreationPayment(CTransaction(tx)));
    tx.vout.emplace_back(PROPERTY_CREATION_COST, PropertyCreationBurnScript());
    BOOST_CHECK(HasPropertyCreationPayment(CTransaction(tx)));
    std::reverse(tx.vout.begin(), tx.vout.end());
    BOOST_CHECK(HasPropertyCreationPayment(CTransaction(tx)));
    tx.vout.front().nValue++;
    BOOST_CHECK(HasPropertyCreationPayment(CTransaction(tx)));
    tx.vout.assign(300, CTxOut(0, CScript() << OP_RETURN));
    tx.vout.emplace_back(PROPERTY_CREATION_COST, PropertyCreationBurnScript());
    BOOST_CHECK(HasPropertyCreationPayment(CTransaction(tx)));
}

BOOST_AUTO_TEST_CASE(strict_height_gate_and_disabled_network_defaults)
{
    for (const std::string& network : {"main", "test", "regtest"}) {
        BOOST_CHECK_EQUAL(ConsensusParams(network).PROPERTY_COST_BLOCK, std::numeric_limits<int>::max());
    }
    BOOST_CHECK(!IsPropertyCreationCostRequired(std::numeric_limits<int>::max()));
    MutableConsensusParams().PROPERTY_COST_BLOCK = 100;
    BOOST_CHECK(!IsPropertyCreationCostRequired(99));
    BOOST_CHECK(!IsPropertyCreationCostRequired(100));
    BOOST_CHECK(IsPropertyCreationCostRequired(101));
    ResetConsensusParams();
}

BOOST_AUTO_TEST_CASE(builder_activation_and_no_duplicate_payment)
{
    for (unsigned char type : {50, 51, 54}) {
        const std::vector<unsigned char> payload{0, 0, 0, type};
        std::vector<std::pair<CScript, int64_t>> outputs;
        BOOST_CHECK_EQUAL(AddPropertyCreationBurnOutput(payload, std::numeric_limits<int>::max(), outputs), 0);
        MutableConsensusParams().PROPERTY_COST_BLOCK = 100;
        BOOST_CHECK_EQUAL(AddPropertyCreationBurnOutput(payload, 99, outputs), 0);
        BOOST_CHECK(outputs.empty());
        BOOST_CHECK_EQUAL(AddPropertyCreationBurnOutput(payload, 100, outputs), PROPERTY_CREATION_COST);
        BOOST_REQUIRE_EQUAL(outputs.size(), 1U);
        BOOST_CHECK(outputs.front().first == PropertyCreationBurnScript());
        BOOST_CHECK_EQUAL(outputs.front().second, PROPERTY_CREATION_COST);
        BOOST_CHECK_EQUAL(AddPropertyCreationBurnOutput(payload, 101, outputs), 0);
        BOOST_CHECK_EQUAL(outputs.size(), 1U);
        outputs.front().second++;
        BOOST_CHECK_EQUAL(AddPropertyCreationBurnOutput(payload, 101, outputs), 0);
        ResetConsensusParams();
    }
    std::vector<std::pair<CScript, int64_t>> split{
        {PropertyCreationBurnScript(), PROPERTY_CREATION_COST / 2},
        {PropertyCreationBurnScript(), PROPERTY_CREATION_COST / 2}};
    MutableConsensusParams().PROPERTY_COST_BLOCK = 0;
    BOOST_CHECK_EQUAL(AddPropertyCreationBurnOutput({0, 0, 0, 50}, 0, split), PROPERTY_CREATION_COST);
    BOOST_CHECK_EQUAL(split.size(), 3U);
    std::vector<std::pair<CScript, int64_t>> outputs;
    BOOST_CHECK_EQUAL(AddPropertyCreationBurnOutput({0, 0, 0}, 100, outputs), 0);
    BOOST_CHECK_EQUAL(AddPropertyCreationBurnOutput({0, 0, 0, 55}, 100, outputs), 0);
    BOOST_CHECK(outputs.empty());
    ResetConsensusParams();
}

BOOST_AUTO_TEST_SUITE_END()

struct PropertyCostSetup : RegTestingSetup {
    unsigned int sequence = 0;
    const COutPoint prevout{uint256S("01"), 0};
    const CScript senderScript = GetScriptForDestination(PKHash(uint160(std::vector<unsigned char>(20, 1))));

    PropertyCostSetup()
    {
        mastercore_init();
        MutableConsensusParams().MSC_XEP_CROWDSALE_BLOCK = 0;
        Coin coin;
        coin.out = CTxOut(100000 * COIN, senderScript);
        view.AddCoin(prevout, std::move(coin), true);
    }

    ~PropertyCostSetup()
    {
        my_crowds.clear();
        mp_tally_map.clear();
        view.SpendCoin(prevout);
        ResetConsensusParams();
    }

    CTransaction transaction(const std::vector<unsigned char>& payload, const std::vector<CTxOut>& payments)
    {
        CMutableTransaction tx;
        tx.vin.emplace_back(prevout);
        tx.nLockTime = ++sequence;
        std::vector<std::pair<CScript, int64_t>> encoded;
        BOOST_REQUIRE(OmniCore_Encode_ClassC(payload, encoded));
        for (const auto& output : encoded) {
            tx.vout.emplace_back(output.second, output.first);
        }
        tx.vout.insert(tx.vout.end(), payments.begin(), payments.end());
        tx.vout.emplace_back(COIN, senderScript);
        return CTransaction(tx);
    }

    int process(const CTransaction& tx, CMPTransaction& omni, int height = 0)
    {
        // Parsing is read-only until explicitly unlocked, as in the RPC path.
        BOOST_REQUIRE_EQUAL(ParseTransaction(tx, height, sequence, omni), 0);
        omni.unlockLogic();
        return omni.interpretPacket();
    }
};

BOOST_FIXTURE_TEST_SUITE(omnicore_property_cost_execution_tests, PropertyCostSetup)

BOOST_AUTO_TEST_CASE(nft_metadata_requires_existing_tokens)
{
    const CTransaction collection = transaction(
        CreatePayload_IssuanceManaged(1, 5, 0, "", "", "metadata-check", "", ""), {});
    CMPTransaction creation;
    BOOST_REQUIRE_EQUAL(process(collection, creation), 0);
    const uint32_t propertyId = pDbSpInfo->findSPByTX(collection.GetHash());
    BOOST_REQUIRE(propertyId > 0);

    std::string metadata = "issuer-data";
    CMPTransaction beforeMint;
    BOOST_CHECK_EQUAL(process(transaction(CreatePayload_SetNonFungibleData(propertyId, 1, 1, 1, metadata), {}), beforeMint), PKT_ERROR_NFT -32);
    BOOST_CHECK(pDbNFT->GetNonFungibleTokenValue(propertyId, 1, NonFungibleStorage::IssuerData).empty());

    CMPTransaction grant;
    BOOST_REQUIRE_EQUAL(process(transaction(CreatePayload_Grant(propertyId, 2, ""), {}), grant), 0);
    CMPTransaction afterMint;
    BOOST_CHECK_EQUAL(process(transaction(CreatePayload_SetNonFungibleData(propertyId, 1, 2, 1, metadata), {}), afterMint), 0);
    BOOST_CHECK_EQUAL(pDbNFT->GetNonFungibleTokenValue(propertyId, 1, NonFungibleStorage::IssuerData), metadata);
    BOOST_CHECK_EQUAL(pDbNFT->GetNonFungibleTokenValue(propertyId, 2, NonFungibleStorage::IssuerData), metadata);

    CMPTransaction outsideMintedRange;
    BOOST_CHECK_EQUAL(process(transaction(CreatePayload_SetNonFungibleData(propertyId, 2, 3, 1, metadata), {}), outsideMintedRange), PKT_ERROR_NFT -32);
    BOOST_CHECK(pDbNFT->GetNonFungibleTokenValue(propertyId, 3, NonFungibleStorage::IssuerData).empty());
}

BOOST_AUTO_TEST_CASE(send_to_many_checked_amounts_and_atomic_balances)
{
    MutableConsensusParams().MSC_SEND_TO_MANY_BLOCK = 0;
    const std::string sender = "stm-sender";
    const std::string victim = "stm-victim";
    const std::string receiver = "stm-receiver";
    const uint32_t property = 1;
    auto execute = [&](const std::vector<std::tuple<uint8_t, uint64_t>>& entries) {
        auto payload = CreatePayload_SendToMany(property, entries);
        CMPTransaction omni;
        omni.Set(sender, "", 0, uint256(), 0, 0, payload.data(), payload.size(), 3, 0);
        omni.addValidStmAddress(1, victim);
        omni.addValidStmAddress(2, receiver);
        omni.addValidStmAddress(3, sender);
        omni.unlockLogic();
        return omni.interpretPacket();
    };
    const uint64_t maximum = std::numeric_limits<int64_t>::max();
    for (const auto& entries : std::vector<std::vector<std::tuple<uint8_t, uint64_t>>>{
            {{1, std::numeric_limits<uint64_t>::max()}, {2, 2}},
            {{1, maximum}, {2, maximum}, {2, 3}},
            {{1, maximum}, {2, 1}}, {{1, 0}}, {{1, maximum + 1}}}) {
        mp_tally_map.clear();
        BOOST_REQUIRE(update_tally_map(sender, property, 1, BALANCE));
        BOOST_REQUIRE(update_tally_map(victim, property, 1, BALANCE));
        BOOST_CHECK_LT(execute(entries), 0);
        BOOST_CHECK_EQUAL(GetTokenBalance(sender, property, BALANCE), 1);
        BOOST_CHECK_EQUAL(GetTokenBalance(victim, property, BALANCE), 1);
        BOOST_CHECK_EQUAL(GetTokenBalance(receiver, property, BALANCE), 0);
    }
    mp_tally_map.clear();
    BOOST_REQUIRE(update_tally_map(sender, property, 10, BALANCE));
    BOOST_CHECK_EQUAL(execute({{1, 2}, {1, 3}, {3, 1}, {2, 4}}), 0);
    BOOST_CHECK_EQUAL(GetTokenBalance(sender, property, BALANCE), 1);
    BOOST_CHECK_EQUAL(GetTokenBalance(victim, property, BALANCE), 5);
    BOOST_CHECK_EQUAL(GetTokenBalance(receiver, property, BALANCE), 4);
    BOOST_CHECK_LT(execute({{2, 2}}), 0);
    BOOST_CHECK_EQUAL(GetTokenBalance(sender, property, BALANCE), 1);

    // Even an inconsistent imported balance must fail before any earlier entry moves.
    mp_tally_map.clear();
    BOOST_REQUIRE(update_tally_map(sender, property, 2, BALANCE));
    BOOST_REQUIRE(update_tally_map(receiver, property, maximum, BALANCE));
    BOOST_CHECK_LT(execute({{1, 1}, {2, 1}}), 0);
    BOOST_CHECK_EQUAL(GetTokenBalance(sender, property, BALANCE), 2);
    BOOST_CHECK_EQUAL(GetTokenBalance(victim, property, BALANCE), 0);
    BOOST_CHECK_EQUAL(GetTokenBalance(receiver, property, BALANCE), maximum);

    mp_tally_map.clear();
    BOOST_REQUIRE(update_tally_map(sender, property, maximum, BALANCE));
    BOOST_CHECK_EQUAL(execute({{1, maximum}}), 0);
    BOOST_CHECK_EQUAL(GetTokenBalance(victim, property, BALANCE), maximum);
}

BOOST_AUTO_TEST_CASE(all_creation_paths_and_ecosystems)
{
    MutableConsensusParams().PROPERTY_COST_BLOCK = -1; // The fixture's containing block is genesis (height 0).
    for (uint8_t ecosystem : {1, 2}) {
        std::vector<std::vector<unsigned char>> payloads{
            CreatePayload_IssuanceFixed(ecosystem, 2, 0, "", "", "fixed", "", "", COIN),
            CreatePayload_IssuanceManaged(ecosystem, 2, 0, "", "", "managed", "", ""),
            CreatePayload_IssuanceManaged(ecosystem, 5, 0, "", "", "NFT", "", "")};
        for (unsigned char version : {0, 1, 2}) {
            auto crowd = CreatePayload_IssuanceVariable(ecosystem, 2, 0, "", "", "crowd", "", "", ecosystem, COIN, 2000000000, 0, 0);
            crowd[1] = version;
            payloads.push_back(crowd);
        }
        for (const auto& payload : payloads) {
            my_crowds.clear();
            const uint32_t next = pDbSpInfo->peekNextSPID(ecosystem);
            const size_t tallySize = mp_tally_map.size();
            for (const std::vector<CTxOut>& outputs : {
                    std::vector<CTxOut>{},
                    std::vector<CTxOut>{CTxOut(PROPERTY_CREATION_COST - 1, PropertyCreationBurnScript())},
                    std::vector<CTxOut>{CTxOut(PROPERTY_CREATION_COST / 2, PropertyCreationBurnScript()), CTxOut(PROPERTY_CREATION_COST / 2, PropertyCreationBurnScript())},
                    std::vector<CTxOut>{CTxOut(PROPERTY_CREATION_COST, senderScript)}}) {
                const CTransaction tx = transaction(payload, outputs);
                CMPTransaction omni;
                BOOST_CHECK_EQUAL(process(tx, omni), PKT_ERROR_SP -51);
                BOOST_CHECK_EQUAL(pDbSpInfo->peekNextSPID(ecosystem), next);
                BOOST_CHECK_EQUAL(pDbSpInfo->findSPByTX(tx.GetHash()), 0U);
                BOOST_CHECK_EQUAL(mp_tally_map.size(), tallySize);
                BOOST_CHECK(my_crowds.empty());
            }
            const CTransaction tx = transaction(payload, {CTxOut(PROPERTY_CREATION_COST + 1, PropertyCreationBurnScript())});
            CMPTransaction omni;
            BOOST_CHECK_EQUAL(process(tx, omni), 0);
            BOOST_CHECK_EQUAL(pDbSpInfo->findSPByTX(tx.GetHash()), next);
            BOOST_CHECK_EQUAL(pDbSpInfo->peekNextSPID(ecosystem), next + 1);
        }
    }
}

BOOST_AUTO_TEST_CASE(exemption_boundary_reparse_and_object_reuse)
{
    auto payload = CreatePayload_IssuanceManaged(1, 2, 0, "", "", "boundary", "", "");
    for (int lastExempt : {1, 0}) {
        MutableConsensusParams().PROPERTY_COST_BLOCK = lastExempt;
        CMPTransaction omni;
        BOOST_CHECK_EQUAL(process(transaction(payload, {}), omni), 0);
    }
    MutableConsensusParams().PROPERTY_COST_BLOCK = -1;
    CMPTransaction reused;
    BOOST_CHECK_EQUAL(process(transaction(payload, {CTxOut(PROPERTY_CREATION_COST, PropertyCreationBurnScript())}), reused), 0);
    reused.SetNull();
    // Reusing an object for an unpaid transaction must not retain payment evidence.
    BOOST_CHECK_EQUAL(process(transaction(payload, {}), reused), PKT_ERROR_SP -51);
    reused.SetNull();
    BOOST_CHECK_EQUAL(process(transaction(payload, {CTxOut(PROPERTY_CREATION_COST, PropertyCreationBurnScript())}), reused), 0);
    reused.SetNull();
    reused.setPropertyCreationPayment(true);
    // Parsing must replace payment evidence, even if the caller prepopulated it.
    BOOST_CHECK_EQUAL(process(transaction(payload, {}), reused), PKT_ERROR_SP -51);
}

BOOST_AUTO_TEST_CASE(reconfirmation_across_boundary_uses_containing_height)
{
    LOCK(cs_main);
    // Synthetic active-chain indexes exercise interpretation and state replay
    // without mining or altering any real chain data.
    CBlockIndex* original = ChainActive().Tip();
    const uint256 firstHash = uint256S("02");
    const uint256 secondHash = uint256S("03");
    CBlockIndex first;
    first.pprev = original;
    first.nHeight = 1;
    first.phashBlock = &firstHash;
    CBlockIndex second;
    second.pprev = &first;
    second.nHeight = 2;
    second.phashBlock = &secondHash;
    struct RestoreTip {
        CBlockIndex* original;
        ~RestoreTip() { ChainActive().SetTip(original); }
    } restore{original};
    ChainActive().SetTip(&second);

    const auto payload = CreatePayload_IssuanceManaged(1, 2, 0, "", "", "reconfirmed", "", "");
    const CTransaction unpaid = transaction(payload, {});
    MutableConsensusParams().PROPERTY_COST_BLOCK = 1;
    const uint32_t expectedId = pDbSpInfo->peekNextSPID(1);
    CMPTransaction before;
    BOOST_REQUIRE_EQUAL(process(unpaid, before, 1), 0); // Active tip is already above the boundary.
    BOOST_CHECK_EQUAL(pDbSpInfo->findSPByTX(unpaid.GetHash()), expectedId);

    clear_all_state();
    MutableConsensusParams().PROPERTY_COST_BLOCK = 1;
    CMPTransaction after;
    BOOST_CHECK_EQUAL(process(unpaid, after, 2), PKT_ERROR_SP -51);
    BOOST_CHECK_EQUAL(pDbSpInfo->peekNextSPID(1), expectedId);
    BOOST_CHECK_EQUAL(pDbSpInfo->findSPByTX(unpaid.GetHash()), 0U);

    clear_all_state();
    MutableConsensusParams().PROPERTY_COST_BLOCK = 1;
    ChainActive().SetTip(&first);
    CMPTransaction replay;
    BOOST_REQUIRE_EQUAL(process(unpaid, replay, 1), 0);
    BOOST_CHECK_EQUAL(pDbSpInfo->findSPByTX(unpaid.GetHash()), expectedId);
}

BOOST_AUTO_TEST_CASE(send_to_many_class_and_recipient_limit_at_activation)
{
    LOCK(cs_main);
    CBlockIndex* original = ChainActive().Tip();
    const uint256 activationHash = uint256S("02");
    CBlockIndex activationBlock;
    activationBlock.pprev = original;
    activationBlock.nHeight = original->nHeight + 1;
    activationBlock.phashBlock = &activationHash;
    struct RestoreTip {
        CBlockIndex* original;
        ~RestoreTip() { ChainActive().SetTip(original); }
    } restore{original};
    ChainActive().SetTip(&activationBlock);
    MutableConsensusParams().OP_RETURN_DATA_SIZE_UPGRADE = activationBlock.nHeight;

    const std::string sender = "stm-sender";
    const std::string receiver = "stm-receiver";
    const uint32_t property = OMNI_PROPERTY_MSC;
    const auto checkTransfer = [&](unsigned int entries, int encoding, int height, int expectedResult) {
        mp_tally_map.clear();
        BOOST_REQUIRE(update_tally_map(sender, property, 100, BALANCE));
        // Repeated destinations still count as separate payload entries.
        const std::vector<std::tuple<uint8_t, uint64_t>> recipients(entries, {1, 1});
        auto payload = CreatePayload_SendToMany(property, recipients);
        CMPTransaction omni;
        omni.Set(sender, "", 0, uint256(), height, 0, payload.data(), payload.size(), encoding, 0);
        omni.addValidStmAddress(1, receiver);
        omni.unlockLogic();
        BOOST_CHECK_EQUAL(omni.interpretPacket(), expectedResult);
        const int64_t credited = expectedResult == 0 ? entries : 0;
        BOOST_CHECK_EQUAL(GetTokenBalance(sender, property, BALANCE), 100 - credited);
        BOOST_CHECK_EQUAL(GetTokenBalance(receiver, property, BALANCE), credited);
    };

    checkTransfer(70, OMNI_CLASS_C, original->nHeight, 0);
    checkTransfer(70, OMNI_CLASS_B, original->nHeight, 0);
    checkTransfer(69, OMNI_CLASS_C, activationBlock.nHeight, 0);
    checkTransfer(70, OMNI_CLASS_C, activationBlock.nHeight, PKT_ERROR_SEND_MANY -31);
    checkTransfer(1, OMNI_CLASS_B, activationBlock.nHeight, PKT_ERROR_SEND_MANY -30);
}

BOOST_AUTO_TEST_CASE(existing_property_sends_and_nft_grants_do_not_pay)
{
    MutableConsensusParams().PROPERTY_COST_BLOCK = 0;
    const auto fixed = transaction(CreatePayload_IssuanceFixed(1, 2, 0, "", "", "existing", "", "", COIN), {});
    CMPTransaction creation;
    BOOST_REQUIRE_EQUAL(process(fixed, creation), 0);
    const uint32_t property = pDbSpInfo->findSPByTX(fixed.GetHash());
    MutableConsensusParams().PROPERTY_COST_BLOCK = -1;
    CMPTransaction send;
    BOOST_CHECK_EQUAL(process(transaction(CreatePayload_SimpleSend(property, COIN / 2), {}), send), 0);

    const auto nft = transaction(CreatePayload_IssuanceManaged(1, 5, 0, "", "", "collection", "", ""),
                                 {CTxOut(PROPERTY_CREATION_COST, PropertyCreationBurnScript())});
    CMPTransaction collection;
    BOOST_REQUIRE_EQUAL(process(nft, collection), 0);
    CMPTransaction grant;
    BOOST_CHECK_EQUAL(process(transaction(CreatePayload_Grant(pDbSpInfo->findSPByTX(nft.GetHash()), 1, ""), {}), grant), 0);
}

BOOST_AUTO_TEST_SUITE_END()
