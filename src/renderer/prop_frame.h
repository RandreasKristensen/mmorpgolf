#pragma once

// Every moving model of one frame (the carts, bags, handled gear, what
// others hold, the bus doors, my club and my figure's gear), built once and
// laid out in groups so each view draws the groups it shows from the one
// upload (renderer/prop_renderer.h): the picture's main and zoomed views,
// the mirrored views (my figure and its gear instead of my club and hand) and
// the sun's shadow map (carts, bags, moving doors, clubs and held props). The
// rear-view glass captured this frame (renderer/cart_mirror.h) is a group of
// its own: the picture draws it with its capture, a pond's mirror in its lit
// colour and the cart mirror's own view not at all.
// Each group is a run of every mesh's instance list (prop_batch.h), so a view
// draws a group as one instanced draw per mesh. GL-free.

#include "game/lighting_loader.h"
#include "game/prop_loader.h"
#include "renderer/cart_mirror.h"
#include "renderer/prop_batch.h"
#include "renderer/render_data.h"

#include <array>
#include <cstddef>
#include <optional>

// `mirror` is a pond's, `cart_mirror` the captured rear-view glass's.
enum class prop_view { scene, mirror, cart_mirror, sun_shadow };

// Instances from the start of one mesh's list.
struct prop_range {
    std::size_t first = 0;
    std::size_t count = 0;
};

// At most two runs of one mesh's list (opaque or blended) of the frame's batch.
struct prop_runs {
    std::array<prop_range, 2> run{};
    int count = 0;
};
// The runs of each mesh's list.
using prop_ranges = std::array<prop_runs, prop_mesh_count>;

class prop_frame {
public:
    // `door_progress`: how far the bus's doors have swung (0 shut, 1 open).
    void build(const render_data& data, const prop_catalog& props, const scene_colors& colors, float door_progress);

    const prop_batch& batch() const { return batch_; }
    // The runs `view` draws of the opaque or blended lists; the scene's leave
    // out the captured glass (glass_ranges).
    prop_ranges ranges(prop_view view, bool blended) const;
    prop_ranges glass_ranges() const;
    // The rear-view glass captured from this frame's eye, if any.
    const std::optional<cart_mirror>& mirror() const { return mirror_; }

private:
    enum group : std::size_t {
        mirror_glass,      // the captured rear-view glass: see above
        carts,             // every view
        others_gear,       // every view
        doors,             // every view
        others_held,       // every view
        mine_in_view,      // scene: my watch as I read it
        mine_gear,         // every view: my figure's gear and the club over my ball
        mine_in_mirror,    // mirror, shadow: what my figure smokes and drinks, its watch
        group_count
    };
    // How long each list was: [blended][mesh].
    using mark = std::array<std::array<std::size_t, prop_mesh_count>, 2>;
    void close(group finished);
    prop_range span(group first, group last, bool blended, std::size_t mesh) const;

    prop_batch batch_;
    std::array<mark, group_count> ends_{};  // where each group ends
    std::optional<cart_mirror> mirror_;
};
