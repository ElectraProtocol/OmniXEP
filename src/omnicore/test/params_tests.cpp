#include <omnicore/omnicore.h>
#include <omnicore/rules.h>

#include <chainparams.h>
#include <test/util/setup_common.h>

#include <boost/test/unit_test.hpp>

#include <stdint.h>
#include <string>

using namespace mastercore;

BOOST_FIXTURE_TEST_SUITE(omnicore_params_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(get_params)
{
    const CConsensusParams& params = ConsensusParams();
    BOOST_CHECK_EQUAL(params.exodusReward, 100);
}

BOOST_AUTO_TEST_CASE(op_return_data_upgrade_keeps_legacy_rules)
{
    auto& params = MutableConsensusParams();
    const int original = params.OP_RETURN_DATA_SIZE_UPGRADE;
    const int height = 2358000;
    for (const uint16_t type : {MSC_TYPE_SIMPLE_SEND, MSC_TYPE_GRANT_PROPERTY_TOKENS,
                               MSC_TYPE_REVOKE_PROPERTY_TOKENS, MSC_TYPE_NONFUNGIBLE_DATA}) {
        BOOST_CHECK(!IsTransactionTypeAllowed(height, OMNI_PROPERTY_MSC, type, MP_TX_PKT_V1));
        BOOST_CHECK(!IsTransactionTypeAllowed(height, OMNI_PROPERTY_TMSC, type, MP_TX_PKT_V1));
    }

    params.OP_RETURN_DATA_SIZE_UPGRADE = height;
    for (const uint16_t type : {MSC_TYPE_SIMPLE_SEND, MSC_TYPE_GRANT_PROPERTY_TOKENS,
                               MSC_TYPE_REVOKE_PROPERTY_TOKENS, MSC_TYPE_NONFUNGIBLE_DATA}) {
        BOOST_CHECK(!IsTransactionTypeAllowed(height - 1, OMNI_PROPERTY_MSC, type, MP_TX_PKT_V1));
        BOOST_CHECK(!IsTransactionTypeAllowed(height - 1, OMNI_PROPERTY_TMSC, type, MP_TX_PKT_V1));
        BOOST_CHECK(IsTransactionTypeAllowed(height, OMNI_PROPERTY_MSC, type, MP_TX_PKT_V1));
        BOOST_CHECK(IsTransactionTypeAllowed(height, OMNI_PROPERTY_MSC, type, MP_TX_PKT_V0));
        BOOST_CHECK(!IsTransactionTypeAllowed(height, OMNI_PROPERTY_XEP, type, MP_TX_PKT_V1));
    }
    BOOST_CHECK(!IsTransactionTypeAllowed(height, OMNI_PROPERTY_MSC, MSC_TYPE_CREATE_PROPERTY_FIXED, MP_TX_PKT_V1));
    params.OP_RETURN_DATA_SIZE_UPGRADE = original;
}

BOOST_AUTO_TEST_CASE(network_restrictions_main)
{
    const CConsensusParams& params = ConsensusParams("main");
    BOOST_CHECK_EQUAL(params.MSC_STO_BLOCK, 342650);
}

BOOST_AUTO_TEST_CASE(network_restrictions_test)
{
    const CConsensusParams& params = ConsensusParams("test");
    BOOST_CHECK_EQUAL(params.MSC_STO_BLOCK, 0);
    BOOST_CHECK_EQUAL(params.MSC_METADEX_BLOCK, 0);
}

BOOST_AUTO_TEST_CASE(ecosystem_restrictions_main)
{
    // Unit tests and mainnet use the same params
    BOOST_CHECK(!IsTransactionTypeAllowed(0, OMNI_PROPERTY_MSC, MSC_TYPE_OFFER_ACCEPT_A_BET, MP_TX_PKT_V0));
    BOOST_CHECK(IsTransactionTypeAllowed(0, OMNI_PROPERTY_TMSC, MSC_TYPE_OFFER_ACCEPT_A_BET, MP_TX_PKT_V0));
}

BOOST_AUTO_TEST_CASE(ecosystem_restrictions_test)
{
    SelectParams(CBaseChainParams::TESTNET);
    BOOST_CHECK(!IsTransactionTypeAllowed(0, OMNI_PROPERTY_MSC, MSC_TYPE_OFFER_ACCEPT_A_BET, MP_TX_PKT_V0));
    BOOST_CHECK(IsTransactionTypeAllowed(0, OMNI_PROPERTY_TMSC, MSC_TYPE_OFFER_ACCEPT_A_BET, MP_TX_PKT_V0));
    // Restore original
    SelectParams(CBaseChainParams::MAIN);
}

BOOST_AUTO_TEST_CASE(update_feature_network)
{
    const std::string& network = Params().NetworkIDString();

    int oldActivationBlock = ConsensusParams(network).MSC_BET_BLOCK;
    int newActivationBlock = 123;

    // Before updated
    BOOST_CHECK(oldActivationBlock != newActivationBlock);
    BOOST_CHECK_EQUAL(oldActivationBlock, ConsensusParams().MSC_BET_BLOCK);
    BOOST_CHECK(!IsTransactionTypeAllowed(newActivationBlock, OMNI_PROPERTY_MSC, MSC_TYPE_OFFER_ACCEPT_A_BET, MP_TX_PKT_V0));

    // Update
    ConsensusParams(network).MSC_BET_BLOCK = newActivationBlock;
    BOOST_CHECK_EQUAL(newActivationBlock, ConsensusParams().MSC_BET_BLOCK);
    BOOST_CHECK(IsTransactionTypeAllowed(newActivationBlock, OMNI_PROPERTY_MSC, MSC_TYPE_OFFER_ACCEPT_A_BET, MP_TX_PKT_V0));

    // Restore original
    ConsensusParams(network).MSC_BET_BLOCK = oldActivationBlock;
    BOOST_CHECK_EQUAL(oldActivationBlock, ConsensusParams().MSC_BET_BLOCK);
}

BOOST_AUTO_TEST_CASE(update_feature)
{
    int oldActivationBlock = ConsensusParams().MSC_BET_BLOCK;
    int newActivationBlock = 123;

    // Before updated
    BOOST_CHECK(oldActivationBlock != newActivationBlock);
    BOOST_CHECK(!IsTransactionTypeAllowed(newActivationBlock, OMNI_PROPERTY_MSC, MSC_TYPE_OFFER_ACCEPT_A_BET, MP_TX_PKT_V0));

    // Update
    MutableConsensusParams().MSC_BET_BLOCK = newActivationBlock;
    BOOST_CHECK_EQUAL(newActivationBlock, ConsensusParams().MSC_BET_BLOCK);
    BOOST_CHECK(IsTransactionTypeAllowed(newActivationBlock, OMNI_PROPERTY_MSC, MSC_TYPE_OFFER_ACCEPT_A_BET, MP_TX_PKT_V0));

    // Restore original
    MutableConsensusParams().MSC_BET_BLOCK = oldActivationBlock;
    BOOST_CHECK_EQUAL(oldActivationBlock, ConsensusParams().MSC_BET_BLOCK);
}


BOOST_AUTO_TEST_SUITE_END()
