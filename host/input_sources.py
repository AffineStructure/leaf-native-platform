"""Route multiple physical controls to logical buttons on one event thread."""


class ButtonSources:
    """Emit a down edge for the first owner and an up edge for the last.

    Supply emit(button, down). Sources can be any hashable identifiers, such as
    ("keyboard", keycode) or ("pointer", contact_id). Buttons are nonempty
    strings. The optional defer(callback) schedules a callback after queued
    events have run, e.g. a GUI's after_idle. Pass timestamps for keyboard
    events on systems that send a release/press pair during auto-repeat.
    """

    def __init__(self, emit, defer=None):
        self._emit = emit
        self._defer = defer
        self._owners = {}
        self._pending = {}

    def press(self, source, button, stamp=None):
        if not isinstance(button, str) or not button:
            raise ValueError("button must be a nonempty string")
        previous = self._owners.get(source)
        pending = self._pending.pop(source, None)
        if previous is not None:
            # Ignore both repeated presses and a matched auto-repeat pair.
            if previous == button and (pending is None or pending[0] == stamp):
                return
            self._release_now(source)
        first = button not in self._owners.values()
        self._owners[source] = button
        if first:
            self._emit(button, True)

    def _release_now(self, source):
        button = self._owners.pop(source, None)
        if button is not None and button not in self._owners.values():
            self._emit(button, False)

    def release(self, source, stamp=None):
        if source not in self._owners:
            return
        if self._defer is None or stamp is None:
            self._pending.pop(source, None)
            self._release_now(source)
            return
        # A new press or reset invalidates this particular callback. Never
        # use timestamp equality alone to release a newly connected source.
        token = (stamp, object())
        self._pending[source] = token

        def finish():
            if self._pending.get(source) is token:
                del self._pending[source]
                self._release_now(source)

        self._defer(finish)

    def release_all(self, *, notify=True):
        """Reset on focus loss or disconnection, invalidating delayed releases.

        Use notify=False only when the destination already has a separate
        global release operation (e.g. the application's pause command).
        """
        buttons = dict.fromkeys(self._owners.values())
        self._owners.clear()
        self._pending.clear()
        if notify:
            for button in buttons:
                self._emit(button, False)
