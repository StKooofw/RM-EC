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
