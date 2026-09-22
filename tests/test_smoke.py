"""Placeholder test so the CI pipeline has something to run."""

import circuitry


def test_package_imports() -> None:
    assert circuitry.__version__ == "0.1.0"
