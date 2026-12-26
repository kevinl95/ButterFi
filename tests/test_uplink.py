"""Unit tests for the Uplink Lambda: decoding what a dongle sends."""
import base64
import json
import unittest
from unittest import mock

from lambda_loader import load_lambda

m = load_lambda('UplinkLambda', env={'SCRAPE_QUEUE_URL': 'queue-url'})
DEV = 'dev-1'


def sidewalk_event(raw):
    # Sidewalk delivers PayloadData as base64 of the payload's ASCII hex.
    return {'WirelessDeviceId': DEV, 'PayloadData': base64.b64encode(raw.hex().encode()).decode()}


class UplinkTests(unittest.TestCase):
    def setUp(self):
        self.sqs = mock.Mock()
        self.iot = mock.Mock()
        boto3 = mock.Mock()
        boto3.client.return_value = self.iot
        for target, fake in (('sqs', self.sqs), ('boto3', boto3)):
            p = mock.patch.object(m, target, fake)
            p.start()
            self.addCleanup(p.stop)

    def test_query_is_queued(self):
        out = m.handler(sidewalk_event(bytes([0x01, 7]) + 'café weather'.encode()), None)
        self.assertEqual(out['statusCode'], 202)
        body = json.loads(self.sqs.send_message.call_args.kwargs['MessageBody'])
        self.assertEqual((body['deviceId'], body['requestId'], body['query']), (DEV, 7, 'café weather'))

    def test_already_raw_payload_is_accepted(self):
        event = {'WirelessDeviceId': DEV, 'PayloadData': base64.b64encode(b'\x01\x02hi').decode()}
        self.assertEqual(m.handler(event, None)['statusCode'], 202)

    def test_resend_is_published_for_the_downlink_lambda(self):
        self.assertEqual(m.handler(sidewalk_event(bytes([0x02, 9, 12])), None)['statusCode'], 200)
        kwargs = self.iot.publish.call_args.kwargs
        self.assertEqual(kwargs['topic'], f'butterfi/resend/{DEV}')
        self.assertEqual(json.loads(kwargs['payload']), {'deviceId': DEV, 'requestId': 9, 'startIdx': 12})

    def test_bad_payloads_are_rejected(self):
        for raw in (b'\x01', bytes([0x01, 3]), bytes([0x02, 3]), bytes([0x02, 3, 1, 2]), bytes([0x03, 3, 1])):
            self.assertEqual(m.handler(sidewalk_event(raw), None)['statusCode'], 400, raw)
        self.assertEqual(m.handler({'WirelessDeviceId': DEV}, None)['statusCode'], 400)
        self.sqs.send_message.assert_not_called()
        self.iot.publish.assert_not_called()


if __name__ == '__main__':
    unittest.main()
