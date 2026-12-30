import pathlib
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import run as runner


class RunnerTests(unittest.TestCase):
    def test_network_detection(self):
        self.assertTrue(runner.user_network("<domain><devices><interface type='user'/></devices></domain>"))
        self.assertTrue(runner.user_network("<domain><devices><interface type='vhostuser'><backend type='passt'/></interface></devices></domain>"))
        self.assertFalse(runner.user_network("<domain><devices><interface type='network'/></devices></domain>"))

    def test_agent_preferred_on_user_network(self):
        with patch.object(runner, "Agent") as agent:
            agent.return_value.run.return_value.returncode = 0
            kind, _ = runner.connect({"agent_user": "tester", "ssh": "tester@host"},
                                     ["virsh"], "test", True)
            self.assertEqual(kind, "agent")
            agent.return_value.call.assert_called_once_with("guest-ping")

    def test_existing_agent_channel_is_not_duplicated(self):
        with patch.object(runner, "run") as run:
            run.return_value.stdout = ("<domain><devices><channel><target "
                                       "name='org.qemu.guest_agent.0'/></channel></devices></domain>")
            runner.ensure_agent_channel(["virsh"], "test", pathlib.Path("/unused"))
            self.assertEqual(run.call_count, 1)

    def test_agent_username_validation(self):
        with self.assertRaises(ValueError):
            runner.Agent(["virsh"], "test", "root;id")

    def test_agent_exec_decodes_output(self):
        agent = runner.Agent(["virsh"], "test", "tester")
        with patch.object(agent, "call", side_effect=[
                {"pid": 12}, {"exited": True, "exitcode": 0, "out-data": "aGVsbG8="}]):
            result = agent.execute("echo hello")
        self.assertEqual(result.stdout, "hello")
        self.assertEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main()
