#include <omnicore/encoding.h>
#include <omnicore/createpayload.h>
#include <omnicore/omnicore.h>
#include <omnicore/tx.h>

#include <omnicore/script.h>

#include <script/script.h>
#include <test/util/setup_common.h>
#include <util/strencodings.h>

#include <boost/test/unit_test.hpp>

#include <stdint.h>
#include <string>
#include <utility>
#include <vector>

// Is reset to a norm value in each test
extern unsigned nMaxDatacarrierBytes;

BOOST_FIXTURE_TEST_SUITE(omnicore_encoding_c_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(class_c_marker)
{
    // Store initial data carrier size
    unsigned nMaxDatacarrierBytesOriginal = nMaxDatacarrierBytes;

    nMaxDatacarrierBytes = 40; // byte

    std::vector<unsigned char> vchMarker;
    vchMarker.push_back(0x6f); // "o"
    vchMarker.push_back(0x6d); // "m"
    vchMarker.push_back(0x6e); // "n"
    vchMarker.push_back(0x69); // "i"

    std::vector<unsigned char> vchPayload = ParseHex(
        "00000000000000010000000006dac2c0");

    std::vector<std::pair<CScript, int64_t> > vecOutputs;
    BOOST_CHECK(OmniCore_Encode_ClassC(vchPayload, vecOutputs));

    // One output was created
    BOOST_CHECK_EQUAL(vecOutputs.size(), 1);

    // Extract the embedded data
    std::pair<CScript, int64_t> pairOutput = vecOutputs.front();
    CScript scriptData = pairOutput.first;

    std::vector<std::string> vstrEmbeddedData;
    BOOST_CHECK(GetScriptPushes(scriptData, vstrEmbeddedData));

    BOOST_CHECK_EQUAL(vstrEmbeddedData.size(), 1);
    std::string strEmbeddedData = vstrEmbeddedData.front();
    std::vector<unsigned char> vchEmbeddedData = ParseHex(strEmbeddedData);

    // The embedded data has a size of the payload plus marker
    BOOST_CHECK_EQUAL(
            vchEmbeddedData.size(),
            vchMarker.size() + vchPayload.size());

    // The output script really starts with the marker
    for (size_t n = 0; n < vchMarker.size(); ++n) {
        BOOST_CHECK_EQUAL(vchMarker[n], vchEmbeddedData[n]);
    }

    // The output script really ends with the payload
    std::vector<unsigned char> vchEmbeddedPayload(
        vchEmbeddedData.begin() + vchMarker.size(),
        vchEmbeddedData.end());

    BOOST_CHECK_EQUAL(HexStr(vchEmbeddedPayload), HexStr(vchPayload));

    // Restore original data carrier size settings
    nMaxDatacarrierBytes = nMaxDatacarrierBytesOriginal;
}

BOOST_AUTO_TEST_CASE(class_c_with_empty_payload)
{
    // Store initial data carrier size
    unsigned nMaxDatacarrierBytesOriginal = nMaxDatacarrierBytes;

    const std::vector<unsigned char> vchEmptyPayload;
    BOOST_CHECK_EQUAL(vchEmptyPayload.size(), 0);

    // Even less than the size of the marker
    nMaxDatacarrierBytes = 0; // byte

    std::vector<std::pair<CScript, int64_t> > vecOutputs;
    BOOST_CHECK(!OmniCore_Encode_ClassC(vchEmptyPayload, vecOutputs));
    BOOST_CHECK_EQUAL(vecOutputs.size(), 0);

    // OP_RETURN, direct push and the four-byte marker.
    nMaxDatacarrierBytes = 6; // byte

    BOOST_CHECK(OmniCore_Encode_ClassC(vchEmptyPayload, vecOutputs));
    BOOST_CHECK_EQUAL(vecOutputs.size(), 1);

    // Restore original data carrier size settings
    nMaxDatacarrierBytes = nMaxDatacarrierBytesOriginal;
}


BOOST_AUTO_TEST_CASE(class_c_script_boundary)
{
    const unsigned int original = nMaxDatacarrierBytes;
    nMaxDatacarrierBytes = MAX_OP_RETURN_RELAY;
    std::vector<std::pair<CScript, int64_t>> outputs;
    const std::vector<unsigned char> exact(OMNI_CLASS_C_MAX_PAYLOAD, 0x61);
    const std::vector<unsigned char> oversized(OMNI_CLASS_C_MAX_PAYLOAD + 1, 0x61);
    BOOST_CHECK(OmniCore_Encode_ClassC(exact, outputs));
    BOOST_CHECK(!OmniCore_Encode_ClassC(oversized, outputs));
    BOOST_CHECK_EQUAL(OmniClassCScriptSize(exact.size()), MAX_OP_RETURN_RELAY);
    BOOST_CHECK_EQUAL(OmniClassCScriptSize(71), 77);
    BOOST_CHECK_EQUAL(OmniClassCScriptSize(72), 79);
    BOOST_CHECK_EQUAL(OmniClassCScriptSize(251), 258);
    BOOST_CHECK_EQUAL(OmniClassCScriptSize(252), 260);
    BOOST_CHECK_EQUAL(outputs.size(), 1);
    nMaxDatacarrierBytes = original;
}

BOOST_AUTO_TEST_CASE(class_c_send_to_many_recipient_boundary)
{
    const unsigned int original = nMaxDatacarrierBytes;
    nMaxDatacarrierBytes = MAX_OP_RETURN_RELAY;

    std::vector<std::tuple<uint8_t, uint64_t>> recipients;
    for (unsigned int output = 1; output <= OMNI_CLASS_C_STM_MAX_RECIPIENTS; ++output) {
        recipients.emplace_back(output, 100000000);
    }
    std::vector<std::pair<CScript, int64_t>> outputs;
    BOOST_CHECK(OmniCore_Encode_ClassC(CreatePayload_SendToMany(113, recipients), outputs));
    BOOST_CHECK_EQUAL(OmniClassCScriptSize(9 + 9 * recipients.size()), 638);
    recipients.emplace_back(70, 100000000);
    BOOST_CHECK(!OmniCore_Encode_ClassC(CreatePayload_SendToMany(113, recipients), outputs));
    BOOST_CHECK_EQUAL(outputs.size(), 1);
    nMaxDatacarrierBytes = original;
}

BOOST_AUTO_TEST_CASE(versioned_op_return_text)
{
    const std::string memo(OMNI_OP_RETURN_MEMO_MAX, 'm');
    const std::string data(OMNI_OP_RETURN_NFT_DATA_MAX, 'd');
    CMPTransaction tx;
    const auto decode = [&tx](std::vector<unsigned char> payload, int encoding = OMNI_CLASS_C) {
        tx.Set("", "", 0, uint256(), 0, 0, payload.data(), payload.size(), encoding, 0);
        return tx.interpret_Transaction();
    };

    auto legacy = CreatePayload_SimpleSend(1, 1);
    legacy.push_back('x');
    BOOST_CHECK(decode(legacy));
    BOOST_CHECK(tx.getSimpleSendMemo().empty());

    auto simple = CreatePayload_SimpleSend(1, 1, memo);
    BOOST_CHECK_EQUAL(simple.size(), OMNI_CLASS_C_MAX_PAYLOAD);
    BOOST_CHECK(decode(simple));
    BOOST_CHECK_EQUAL(tx.getSimpleSendMemo(), memo);
    BOOST_CHECK(!decode(simple, OMNI_CLASS_B));
    simple.back() = 'x';
    BOOST_CHECK(!decode(simple));
    BOOST_CHECK(!decode(CreatePayload_SimpleSend(1, 1, memo + "x")));
    BOOST_CHECK(!decode(CreatePayload_SimpleSend(1, 1, std::string("a\0b", 3))));

    BOOST_CHECK(decode(CreatePayload_Grant(1, 1, memo, true)));
    BOOST_CHECK_EQUAL(tx.getNonFungibleData(), memo);
    BOOST_CHECK(decode(CreatePayload_Revoke(1, 1, memo, true)));
    BOOST_CHECK_EQUAL(tx.getRevokeMemo(), memo);
    BOOST_CHECK(decode(CreatePayload_SetNonFungibleData(1, 1, 1, 1, data, true)));
    BOOST_CHECK_EQUAL(tx.getNonFungibleData(), data);
    BOOST_CHECK(!decode(CreatePayload_SetNonFungibleData(1, 1, 1, 0, data + "x", true)));
}

BOOST_AUTO_TEST_SUITE_END()
