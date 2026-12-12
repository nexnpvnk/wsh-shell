"""Line editing over a terminal connection."""

from .conftest import ShellSession


def test_delete_keeps_cursor_and_shifts_suffix(session: ShellSession) -> None:
    session.type("wsh --pXYng")
    session.press("left", 4)
    session.drain()
    session.press("delete", 2)
    assert session.read_raw() == b"\x1b[P" * 2
    session.type("i")
    assert b"pong" in session.enter()


def test_delete_at_end_leaves_command_intact(session: ShellSession) -> None:
    session.press("delete")
    session.type("wsh --ping")
    session.press("delete")
    assert b"pong" in session.enter()


def test_backspace_removes_character_on_left(session: ShellSession) -> None:
    session.type("wsh --pXing")
    session.press("left", 3)
    session.press("backspace")
    assert b"pong" in session.enter()
