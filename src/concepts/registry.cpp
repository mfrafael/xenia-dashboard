// ORION Media Center - The list of UI designs, in switcher order.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concepts/concepts.hpp"

namespace hui::app
{

std::span<const ConceptFactory> concept_registry()
{
    static constexpr ConceptFactory kFactories[] = {concepts::make_blades, concepts::make_nxe,
                                                    concepts::make_kinect, concepts::make_metro};
    return kFactories;
}

} // namespace hui::app
