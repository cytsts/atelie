# SPDX-License-Identifier: MIT
"""O mouse de quem testa a janela do editor numa tela virtual."""


class Hand:
    """O mouse, em pontos da janela."""
    def __init__(self, screen, p):
        self.t, self.p = screen, p
        screen.connect(), screen.promise_borders(), screen.focus(), screen.move_to(100, 300)
        p.expect(lambda: p.last("mouse") not in ("", "mouse 0 0"), "o mouse está na janela")
        before = p.last("mouse")
        screen.move_to(120, 320)
        p.expect(lambda: p.last("mouse") != before, "e anda")
        x, y = (int(v) for v in p.last("mouse").split()[1:])
        self.left, self.top = 120 - x, 320 - y            # onde a janela ficou na tela

    def to(self, x, y):
        self.t.move_to(self.left + round(x), self.top + round(y))

    def carry(self, start, end, steps=8):
        """Aperta num ponto e vai até o outro, sem soltar."""
        self.to(*start), self.t.hold(1, True)
        for i in range(1, steps + 1):
            self.to(start[0] + (end[0] - start[0]) * i / steps, start[1] + (end[1] - start[1]) * i / steps)

    def drop(self):
        self.t.hold(1, False)
