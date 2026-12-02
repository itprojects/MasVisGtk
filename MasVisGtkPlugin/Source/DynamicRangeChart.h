/*
Copyright 2025-2026 ITProjects

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

class DynamicRangeChart final : public juce::DialogWindow
{
public:
    explicit DynamicRangeChart(
        std::string name,
        juce::Colour colour,
        bool escape_closes
    ) : DialogWindow(name, colour, escape_closes)
    {
        drawable_chart = juce::Drawable::createFromSVGString(svg_string_dynamic_range_chart);

        if (!drawable_chart) return;

        drawable_component_ = std::make_unique<juce::DrawableComponent>(*drawable_chart);

        setUsingNativeTitleBar(true);
        addAndMakeVisible(drawable_component_.get());

        setTitleBarButtonsRequired(juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, false);// close button only
        setResizable(false, false);
        setSize(400, 530);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }

    void resized() override
    {
        if (drawable_component_)
        {
            auto area = getLocalBounds();
            drawable_component_->setBounds(area);
            drawable_component_->setTransformToFit(area.toFloat(), juce::RectanglePlacement::onlyReduceInSize);
        }
    }

    void minimiseButtonPressed() override
    {
        setMinimised (true);
    }

    void closeButtonPressed() override
    {
        delete this;//exitModalState(0);
    }

private:
    const juce::String svg_string_dynamic_range_chart = R"(
        <svg width="295" height="530" xmlns="http://www.w3.org/2000/svg">

            <!-- Legend -->
            <text x="85" y="20" font-size="10" fill="white" text-anchor="start">OVERCOMPRESSED, UNPLEASANT (RED)</text>
            <text x="85" y="30" font-size="10" fill="white" text-anchor="start">TRANSITIONAL (YELLOW)</text>
            <text x="85" y="40" font-size="10" fill="white" text-anchor="start">DYNAMIC, PLEASANT (GREEN)</text>

            <!-- Table Headers -->

            <text x="85" y="60" font-size="14" fill="white" text-anchor="start" font-weight="bold">Synth</text>
            <text x="85" y="77" font-size="14" fill="white" text-anchor="start">Goa</text>
            <text x="85" y="90" font-size="14" fill="white" text-anchor="start">Disco</text>
            <text x="85" y="105" font-size="14" fill="white" text-anchor="start">Trance</text>
            <text x="85" y="120" font-size="14" fill="white" text-anchor="start">Electro</text>

            <text x="85" y="135" font-size="14" fill="white" text-anchor="start">House</text>
            <text x="85" y="150" font-size="14" fill="white" text-anchor="start">Techno</text>

            <text x="160" y="60" font-size="14" fill="white" text-anchor="start" font-weight="bold">Radio</text>
            <text x="160" y="75" font-size="14" fill="white" text-anchor="start">Pop</text>
            <text x="160" y="90" font-size="14" fill="white" text-anchor="start">Rock</text>
            <text x="160" y="105" font-size="14" fill="white" text-anchor="start">RnB</text>
            <text x="160" y="120" font-size="14" fill="white" text-anchor="start">Blues</text>
            <text x="160" y="135" font-size="14" fill="white" text-anchor="start">Hip-Hop</text>
            <text x="160" y="150" font-size="14" fill="white" text-anchor="start">Hard Rock</text>

            <text x="240" y="60" font-size="14" fill="white" text-anchor="start" font-weight="bold">Acoustic</text>
            <text x="240" y="75" font-size="14" fill="white" text-anchor="start">Jazz</text>
            <text x="240" y="90" font-size="14" fill="white" text-anchor="start">Folk</text>
            <text x="240" y="105" font-size="14" fill="white" text-anchor="start">Country</text>
            <text x="240" y="120" font-size="14" fill="white" text-anchor="start">Classic</text>
            <text x="240" y="135" font-size="14" fill="white" text-anchor="start">Chill-out</text>
            <text x="240" y="150" font-size="14" fill="white" text-anchor="start">Relax</text>

            <!-- Table Rows -->
            <text x="75" y="180" font-size="14" fill="white" text-anchor="end">DR 04</text>

            <rect x="85" y="160" width="70" height="30" fill="red" stroke="black" stroke-width="1" />
            <rect x="155" y="160" width="70" height="30" fill="red" stroke="black" stroke-width="1" />
            <rect x="225" y="160" width="70" height="30" fill="red" stroke="black" stroke-width="1" />

            <text x="75" y="210" font-size="14" fill="white" text-anchor="end">DR 05</text>

            <rect x="85" y="190" width="70" height="30" fill="red" stroke="black" stroke-width="1" />
            <rect x="155" y="190" width="70" height="30" fill="red" stroke="black" stroke-width="1" />
            <rect x="225" y="190" width="70" height="30" fill="red" stroke="black" stroke-width="1" />

            <text x="75" y="240" font-size="14" fill="white" text-anchor="end">DR 06</text>

            <rect x="85" y="220" width="70" height="30" fill="yellow" stroke="black" stroke-width="1" />
            <rect x="155" y="220" width="70" height="30" fill="red" stroke="black" stroke-width="1" />
            <rect x="225" y="220" width="70" height="30" fill="red" stroke="black" stroke-width="1" />

            <text x="75" y="270" font-size="14" fill="white" text-anchor="end">DR 07</text>

            <rect x="85" y="250" width="70" height="30" fill="yellow" stroke="black" stroke-width="1" />

            <rect x="155" y="250" width="70" height="30" fill="red" stroke="black" stroke-width="1" />

            <rect x="225" y="250" width="70" height="30" fill="red" stroke="black" stroke-width="1" />

            <text x="75" y="300" font-size="14" fill="white" text-anchor="end">DR 08</text>

            <rect x="85" y="280" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="155" y="280" width="70" height="30" fill="yellow" stroke="black" stroke-width="1" />
            <rect x="225" y="280" width="70" height="30" fill="red" stroke="black" stroke-width="1" />


            <text x="75" y="330" font-size="14" fill="white" text-anchor="end">DR 09</text>

            <rect x="85" y="310" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="155" y="310" width="70" height="30" fill="yellow" stroke="black" stroke-width="1" />

            <rect x="225" y="310" width="70" height="30" fill="red" stroke="black" stroke-width="1" />

            <text x="75" y="360" font-size="14" fill="white" text-anchor="end">DR 10</text>


            <rect x="85" y="340" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="155" y="340" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="225" y="340" width="70" height="30" fill="yellow" stroke="black" stroke-width="1" />


            <text x="75" y="390" font-size="14" fill="white" text-anchor="end">DR 11</text>


            <rect x="85" y="370" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="155" y="370" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="225" y="370" width="70" height="30" fill="yellow" stroke="black" stroke-width="1" />

            <text x="75" y="420" font-size="14" fill="white" text-anchor="end">DR 12</text>

            <rect x="85" y="400" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="155" y="400" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="225" y="400" width="70" height="30" fill="green" stroke="black" stroke-width="1" />

            <text x="75" y="450" font-size="14" fill="white" text-anchor="end">DR 13</text>

            <rect x="85" y="430" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="155" y="430" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="225" y="430" width="70" height="30" fill="green" stroke="black" stroke-width="1" />


            <text x="75" y="480" font-size="14" fill="white" text-anchor="end">&#8805; DR 14</text>

            <rect x="85" y="460" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="155" y="460" width="70" height="30" fill="green" stroke="black" stroke-width="1" />
            <rect x="225" y="460" width="70" height="30" fill="green" stroke="black" stroke-width="1" />

        </svg>
    )";

    std::unique_ptr<juce::Drawable> drawable_chart;
    std::unique_ptr<juce::DrawableComponent> drawable_component_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DynamicRangeChart);
};
