# Components

A component gives an object behaviour while the scene plays. An object can have up to eight.

## Make a lift with a switch

1. Add a box for the lift. In **Body and parent**, set its body to **Static**.
2. In **Components**, click **Add component** and select **Move**. Set `y` to 3 and `channel` to 1.
3. Add a second box for the plate. Set its body to **Static**.
4. Give the plate a **Switch**. Set its `channel` to 1.
5. Select **Developer → Walk in scene** and step on the plate. The lift goes up. It comes down when you step off.

A dynamic object on the plate also holds the switch.

## Types

| Type | Use | Fields |
|---|---|---|
| Spin | Turns the object | `x` `y` `z` in degrees per second, `channel` |
| Move | Platforms, lifts, sliding doors | `x` `y` `z` in meters, `seconds` for one way, `wait` at each end, `channel` |
| Switch | Turns a channel on while something touches it | `channel`, `stay` to stay on after the first touch |
| Push | Throws dynamic objects | `x` `y` `z` in meters per second |
| Vanish | Goes away after a touch | `delay`, `back` to return after some seconds. 0: never |

- A channel is a number that connects components. With channel 0, Spin and Move always run.
- Spin and Move need an object that is not Dynamic. Switch, Push and Vanish need a body or a trigger.
- A lift that goes fast and stops suddenly throws what stands on it.
- Move and Spin also work on groups. The children follow.
- An exact mesh shape can move, but it carries nothing.
- Time trials do not run components.
- An older build of Studio cannot open a level with components.

## Write your own type

```cpp
#include <engine/component.hpp>
struct Alarm : engine::Behaviour {
    float seconds;
    explicit Alarm(const engine::Component& c) : seconds(c.values.at("seconds")) {}
    void start() override {}                         // Once, before the first step.
    void update(float dt) override {}                // Before each physics step.
    void touch(size_t other, bool begin) override {} // Something came or left. other can be engine::player.
};
engine::registerComponent({"Alarm", "Rings after a touch", {{"seconds", 3, 0, 60}}, engine::ComponentType::Needs::Solid,
                           [](const engine::Component& c) -> std::unique_ptr<engine::Behaviour> { return std::make_unique<Alarm>(c); }});
```

1. Register the type before you make `Components`.
2. Make a `Physics` and a `Components` from the same level.
3. Call `Components::step` in place of `Physics::step`.
4. Do not draw the objects in `Components::hidden`.

In a behaviour, `world` has `move`, `show`, `send`, `on`, `object` and `physics`. `self` is the object's index. An error stops that component only, and goes to the log. Studio does not have the types of your program: it shows a message and keeps them in the file.
