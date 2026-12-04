import unittest
from engineering import generate, timeline
import json
from pathlib import Path

class EngineeringTests(unittest.TestCase):
    def test_generation(self):
        config = json.loads(Path('robots/wheeled/bench.json').read_text())
        self.assertEqual(generate(config), Path('robots/wheeled/bench.inc').read_text())
        config['wheels'][1]['id'] = config['wheels'][0]['id']
        with self.assertRaises(ValueError):
            generate(config)

    def test_timeline(self):
        result = timeline(['00000004 00000002 00000003 fffffffe 0000000c 00000005',
                           'drop 20 8', 'recover 21 2', 'timeout 22 3', 'truncated'])
        self.assertEqual(result['malformed'], 1)
        self.assertEqual([event['kind'] for event in result['events']], ['fault','drop','recover','timeout'])
        self.assertEqual(result['events'][0]['level'], 'FATAL')

    def test_robot_link_events_keep_capture_order_across_tick_wrap(self):
        result = timeline([
            'RMEC_ROBOT_LINK_V1 4294967295 0 2',
            'RMEC_ROBOT_LINK_V1 0 0 1',
            'RMEC_ROBOT_LINK_V1 1 10 2',
            'RMEC_ROBOT_LINK_V1 4294967296 0 2',
            'RMEC_ROBOT_LINK_V1 2 11 1',
            'RMEC_ROBOT_LINK_V1 2 0 0',
        ])
        self.assertEqual(result['malformed'], 3)
        self.assertEqual(result['events'], [
            dict(kind='robot_link', ms=4294967295, source=0, state='offline'),
            dict(kind='robot_link', ms=0, source=0, state='online'),
            dict(kind='robot_link', ms=1, source=10, state='offline'),
        ])
