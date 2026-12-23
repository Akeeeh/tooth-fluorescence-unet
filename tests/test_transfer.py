import unittest
from unittest.mock import patch

import torch

from train import FluorescenceUNet, initialize_e0, train


class TransferTests(unittest.TestCase):
    def setUp(self):
        torch.set_num_threads(2)
        self.model = FluorescenceUNet("E0")
        self.state = FluorescenceUNet("E0").state_dict()
        self.source = dict(model=self.state, config=dict(experiment="E0"), epoch=18)

    def load(self, encoder_only=False):
        with patch("train.load_checkpoint", return_value=self.source), patch("train.file_sha256", return_value="abc"):
            return initialize_e0(self.model, "example.pt", encoder_only)

    def test_encoder_then_full(self):
        original = self.model.head.weight.detach().clone()
        self.assertEqual(self.load(True)["mode"], "encoder")
        self.assertTrue(torch.equal(original, self.model.head.weight))
        for key, value in self.model.state_dict().items():
            if key.startswith("encoder."):
                self.assertTrue(torch.equal(value, self.state[key]))
        self.assertEqual(self.load()["mode"], "full")
        self.assertTrue(torch.equal(self.model.head.weight, self.state["head.weight"]))

    def test_wrong_architecture(self):
        self.source["config"]["experiment"] = "E2"
        with self.assertRaisesRegex(ValueError, "E0"):
            self.load()

    def test_wrong_shape_or_missing_key(self):
        self.state["head.weight"] = torch.zeros(1)
        with self.assertRaisesRegex(ValueError, "shapes"):
            self.load(True)
        del self.state["head.weight"]
        with self.assertRaisesRegex(ValueError, "keys"):
            self.load()

    def test_conflicting_modes(self):
        with self.assertRaises(ValueError):
            train({}, None, None, resume="a", pretrained="b")
        with self.assertRaises(ValueError):
            train({}, None, None, encoder_only=True)
