"""Level: is it lying flat? One screen, made of what the panel offers a tool (TOOLS.md, "What the panel tells a
tool"): the motion sensor, the clicker, and a store that is kept. It clicks once each time the panel comes level.

The screen is asked for its rows again every second and after every tap, so there is nothing to refresh."""
import math

from lightsdk import Button, LightScreen, LightViewModel, Text, initial_screen, light, run


class Level(LightViewModel):
    def __init__(self):
        self.was_level = False
        self.best = light.data_store.get("best")  # the flattest it has lain: kept from one start to the next

    def read(self):
        """-> (degrees off level, all the sensor says), or None with no sensor wired."""
        m = light.motion() or light.tilt()
        if not m:
            return None
        x, y, z = m["down"]
        off = math.degrees(math.atan2(math.hypot(x, y), abs(z)))
        if off < 1 and not self.was_level:
            light.click("tap")  # felt in the case
        self.was_level = off < 1
        if self.best is None or off < self.best:
            self.best = light.data_store["best"] = round(off, 2)
        return off, m

    def forget(self):
        light.data_store.pop("best", None)
        self.best = None


@initial_screen
class LevelScreen(LightScreen):
    view_model_class = Level

    def content(self):
        got = self.view_model.read()
        if got is None:
            return [Text("No motion sensor."), Text("See Apps, Motion.")]
        off, m = got
        rows = [Text("LEVEL" if off < 1 else "%.1f degrees off level" % off),
                Button("Flattest yet", self.view_model.forget, value="%.2f" % self.view_model.best, help="A tap forgets it.")]
        if "warm" in m:
            rows.append(Text("The chip is %.0f C warm" % m["warm"]))
        return rows


if __name__ == "__main__":
    run()
