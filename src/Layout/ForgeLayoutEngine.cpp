#include "ForgeUI/Layout/ForgeLayoutEngine.h"
#include <algorithm>

namespace forge {

void ForgeLayoutEngine::ComputeLayout(ForgeStorage& storage, float rootWidth, float rootHeight) noexcept {
    if (storage.Count() == 0) return;

    MeasurePass(storage, rootWidth, rootHeight);
    ArrangePass(storage, rootWidth, rootHeight);
}

uint32_t ForgeLayoutEngine::ComputeLayoutIncremental(ForgeStorage& storage, float rootWidth, float rootHeight) noexcept {
    const size_t count = storage.Count();
    if (count == 0) return 0;

    ForgeLayoutArray& arr = storage.Layout();
    ForgeDirtyFlags* dirty = arr.dirtyFlags;
    if (!dirty) {
        ComputeLayout(storage, rootWidth, rootHeight);
        return static_cast<uint32_t>(count);
    }

    const ForgeLayoutConfig* layouts = arr.layouts;
    const uint32_t* parentIdx = arr.parentIndex;
    const uint32_t* childCounts = arr.childCount;
    const uint32_t* subtreeSizes = arr.subtreeSize;
    float* compW = arr.computedWidth;
    float* compH = arr.computedHeight;
    float* compX = arr.computedX;
    float* compY = arr.computedY;
    ForgeCullFlags* cullFlags = arr.cullFlags;
    ForgeRect* clipRects = arr.clipRects;

    uint32_t processed = 0;

    // Bottom-up measure pass: only re-measure nodes marked SizeDirty or SubtreeDirty.
    for (size_t idx = count; idx > 0; --idx) {
        const uint32_t i = static_cast<uint32_t>(idx - 1);
        const ForgeDirtyFlags flags = dirty[i];
        if ((flags & (ForgeDirtyFlags::SizeDirty | ForgeDirtyFlags::SubtreeDirty)) == ForgeDirtyFlags::Clean) {
            continue;
        }
        ++processed;

        const ForgeLayoutConfig& layout = layouts[i];
        const float padH = layout.padding.x + layout.padding.z;
        const float padV = layout.padding.y + layout.padding.w;
        float w = 0.0f;
        float h = 0.0f;

        if (layout.width.mode == ForgeSizingMode::Fixed) {
            w = layout.width.value;
        } else if (layout.width.mode == ForgeSizingMode::Percent) {
            uint32_t p = parentIdx[i];
            float parentW = (p == i) ? rootWidth : compW[p];
            w = (parentW * layout.width.value) / 100.0f;
        }

        if (layout.height.mode == ForgeSizingMode::Fixed) {
            h = layout.height.value;
        } else if (layout.height.mode == ForgeSizingMode::Percent) {
            uint32_t p = parentIdx[i];
            float parentH = (p == i) ? rootHeight : compH[p];
            h = (parentH * layout.height.value) / 100.0f;
        }

        if (childCounts[i] == 0) {
            if (layout.width.mode == ForgeSizingMode::FitContent && w == 0.0f) w = padH;
            if (layout.height.mode == ForgeSizingMode::FitContent && h == 0.0f) h = padV;
        } else if (layout.width.mode == ForgeSizingMode::FitContent || layout.height.mode == ForgeSizingMode::FitContent) {
            float childSumMain = 0.0f;
            float childMaxCross = 0.0f;
            uint32_t c = i + 1;
            const uint32_t endChild = i + subtreeSizes[i];
            uint32_t directChildren = 0;

            while (c < endChild && c < count) {
                if (parentIdx[c] == i) {
                    const ForgeLayoutConfig& childLayout = layouts[c];
                    const float cmX = childLayout.margin.x + childLayout.margin.z;
                    const float cmY = childLayout.margin.y + childLayout.margin.w;
                    if (layout.direction == ForgeFlexDirection::Row) {
                        childSumMain += compW[c] + cmX;
                        childMaxCross = std::max(childMaxCross, compH[c] + cmY);
                    } else {
                        childSumMain += compH[c] + cmY;
                        childMaxCross = std::max(childMaxCross, compW[c] + cmX);
                    }
                    ++directChildren;
                }
                c += subtreeSizes[c];
            }

            if (directChildren > 1) childSumMain += (directChildren - 1) * layout.gap;
            if (layout.width.mode == ForgeSizingMode::FitContent) {
                w = (layout.direction == ForgeFlexDirection::Row ? childSumMain : childMaxCross) + padH;
            }
            if (layout.height.mode == ForgeSizingMode::FitContent) {
                h = (layout.direction == ForgeFlexDirection::Row ? childMaxCross : childSumMain) + padV;
            }
        }

        if (i == 0) {
            if (layout.width.mode == ForgeSizingMode::FitContent && w == 0.0f) w = rootWidth;
            if (layout.height.mode == ForgeSizingMode::FitContent && h == 0.0f) h = rootHeight;
            if (layout.width.mode == ForgeSizingMode::Percent) w = rootWidth;
            if (layout.height.mode == ForgeSizingMode::Percent) h = rootHeight;
        }

        if (compW[i] != w || compH[i] != h) {
            compW[i] = w;
            compH[i] = h;
            dirty[i] |= ForgeDirtyFlags::OffsetDirty;
            uint32_t p = parentIdx[i];
            if (p != i) dirty[p] |= ForgeDirtyFlags::SubtreeDirty;
        }
    }

    // Exit in O(1) when root and all descendants are clean.
    const bool rootDirty = (dirty[0] != ForgeDirtyFlags::Clean);
    if (!rootDirty && processed == 0) {
        return 0;
    }

    // Top-down arrange pass skipping completely clean subtrees via subtreeSize jumps.
    compX[0] = 0.0f;
    compY[0] = 0.0f;
    clipRects[0] = ForgeRect{0.0f, 0.0f, rootWidth, rootHeight};

    for (uint32_t i = 0; i < count; ++i) {
        if (dirty[i] == ForgeDirtyFlags::Clean) {
            uint32_t subSize = subtreeSizes[i];
            if (subSize > 1) {
                i += (subSize - 1);
            }
            continue;
        }

        if ((cullFlags[i] & ForgeCullFlags::Offscreen) != ForgeCullFlags::None) {
            dirty[i] = ForgeDirtyFlags::Clean;
            uint32_t subSize = subtreeSizes[i];
            if (subSize > 1) {
                i += (subSize - 1);
            }
            continue;
        }

        const uint32_t childCount = childCounts[i];
        if (childCount == 0) {
            dirty[i] = ForgeDirtyFlags::Clean;
            continue;
        }

        const float parentX = compX[i];
        const float parentY = compY[i];
        const float parentW = compW[i];
        const float parentH = compH[i];
        const ForgeLayoutConfig& layout = layouts[i];
        const bool isRow = (layout.direction == ForgeFlexDirection::Row);

        ForgeRect parentClip = clipRects[i];
        if (layout.clipContent) {
            parentClip = parentClip.Intersect(ForgeRect{parentX, parentY, parentW, parentH});
        }

        const float innerW = std::max(0.0f, parentW - (layout.padding.x + layout.padding.z));
        const float innerH = std::max(0.0f, parentH - (layout.padding.y + layout.padding.w));
        const uint32_t endChild = i + subtreeSizes[i];

        float totalFixedMain = 0.0f;
        float totalGrowWeight = 0.0f;
        uint32_t directChildren = 0;

        uint32_t c = i + 1;
        while (c < endChild && c < count) {
            if (parentIdx[c] == i) {
                const ForgeLayoutConfig& childLayout = layouts[c];
                const float cmMain = isRow ? (childLayout.margin.x + childLayout.margin.z)
                                           : (childLayout.margin.y + childLayout.margin.w);
                const ForgeDimension& mainDim = isRow ? childLayout.width : childLayout.height;
                if (mainDim.mode == ForgeSizingMode::Grow) {
                    totalGrowWeight += (mainDim.value > 0.0f ? mainDim.value : 1.0f);
                    totalFixedMain += cmMain;
                } else {
                    totalFixedMain += (isRow ? compW[c] : compH[c]) + cmMain;
                }
                ++directChildren;
            }
            c += subtreeSizes[c];
        }

        const float gapTotal = (directChildren > 1) ? (directChildren - 1) * layout.gap : 0.0f;
        const float availableMain = isRow ? innerW : innerH;
        float remainingSpace = std::max(0.0f, availableMain - totalFixedMain - gapTotal);

        if (totalGrowWeight > 0.0f && remainingSpace > 0.0f) {
            c = i + 1;
            while (c < endChild && c < count) {
                if (parentIdx[c] == i) {
                    const ForgeLayoutConfig& childLayout = layouts[c];
                    const ForgeDimension& mainDim = isRow ? childLayout.width : childLayout.height;
                    if (mainDim.mode == ForgeSizingMode::Grow) {
                        const float weight = (mainDim.value > 0.0f ? mainDim.value : 1.0f);
                        const float allocated = (remainingSpace * weight) / totalGrowWeight;
                        if (isRow) compW[c] = allocated;
                        else compH[c] = allocated;
                    }
                }
                c += subtreeSizes[c];
            }
            remainingSpace = 0.0f;
        }

        float mainOffset = 0.0f;
        float extraSpacing = 0.0f;
        if (layout.justify == ForgeJustify::Center) mainOffset = remainingSpace * 0.5f;
        else if (layout.justify == ForgeJustify::End) mainOffset = remainingSpace;
        else if (layout.justify == ForgeJustify::SpaceBetween && directChildren > 1) {
            extraSpacing = remainingSpace / static_cast<float>(directChildren - 1);
        } else if (layout.justify == ForgeJustify::SpaceAround && directChildren > 0) {
            extraSpacing = remainingSpace / static_cast<float>(directChildren);
            mainOffset = extraSpacing * 0.5f;
        }

        float curMain = mainOffset;
        c = i + 1;
        while (c < endChild && c < count) {
            if (parentIdx[c] == i) {
                const ForgeLayoutConfig& childLayout = layouts[c];
                float childW = compW[c];
                float childH = compH[c];
                float posX = 0.0f;
                float posY = 0.0f;

                if (isRow) {
                    if (layout.alignment == ForgeAlignment::Stretch && childLayout.height.mode != ForgeSizingMode::Fixed) {
                        childH = std::max(0.0f, innerH - (childLayout.margin.y + childLayout.margin.w));
                        compH[c] = childH;
                    }
                    float crossOffset = 0.0f;
                    float availCross = std::max(0.0f, innerH - (childLayout.margin.y + childLayout.margin.w));
                    if (layout.alignment == ForgeAlignment::Center) crossOffset = (availCross - childH) * 0.5f;
                    else if (layout.alignment == ForgeAlignment::End) crossOffset = availCross - childH;
                    posX = parentX + layout.padding.x + curMain + childLayout.margin.x;
                    posY = parentY + layout.padding.y + crossOffset + childLayout.margin.y;
                    curMain += childW + childLayout.margin.x + childLayout.margin.z + layout.gap + extraSpacing;
                } else {
                    if (layout.alignment == ForgeAlignment::Stretch && childLayout.width.mode != ForgeSizingMode::Fixed) {
                        childW = std::max(0.0f, innerW - (childLayout.margin.x + childLayout.margin.z));
                        compW[c] = childW;
                    }
                    float crossOffset = 0.0f;
                    float availCross = std::max(0.0f, innerW - (childLayout.margin.x + childLayout.margin.z));
                    if (layout.alignment == ForgeAlignment::Center) crossOffset = (availCross - childW) * 0.5f;
                    else if (layout.alignment == ForgeAlignment::End) crossOffset = availCross - childW;
                    posX = parentX + layout.padding.x + crossOffset + childLayout.margin.x;
                    posY = parentY + layout.padding.y + curMain + childLayout.margin.y;
                    curMain += childH + childLayout.margin.y + childLayout.margin.w + layout.gap + extraSpacing;
                }

                if (compX[c] != posX || compY[c] != posY) {
                    compX[c] = posX;
                    compY[c] = posY;
                    dirty[c] |= ForgeDirtyFlags::OffsetDirty;
                }
                clipRects[c] = parentClip;
                if (childW > 0.0f && childH > 0.0f) {
                    ForgeRect childBounds{posX, posY, childW, childH};
                    if (!childBounds.Overlaps(parentClip)) {
                        cullFlags[c] = cullFlags[c] | ForgeCullFlags::Offscreen;
                    }
                }
            }
            c += subtreeSizes[c];
        }

        dirty[i] = ForgeDirtyFlags::Clean;
    }

    return processed;
}

void ForgeLayoutEngine::MeasurePass(ForgeStorage& storage, float rootWidth, float rootHeight) noexcept {
    size_t count = storage.Count();
    if (count == 0) return;

    ForgeLayoutArray& arr = storage.Layout();
    const ForgeLayoutConfig* layouts = arr.layouts;
    const uint32_t* parentIdx = arr.parentIndex;
    const uint32_t* childCounts = arr.childCount;
    const uint32_t* subtreeSizes = arr.subtreeSize;
    float* compW = arr.computedWidth;
    float* compH = arr.computedHeight;

    for (size_t idx = count; idx > 0; --idx) {
        uint32_t i = static_cast<uint32_t>(idx - 1);
        const ForgeLayoutConfig& layout = layouts[i];

        float padH = layout.padding.x + layout.padding.z;
        float padV = layout.padding.y + layout.padding.w;

        float w = 0.0f;
        float h = 0.0f;

        if (layout.width.mode == ForgeSizingMode::Fixed) {
            w = layout.width.value;
        } else if (layout.width.mode == ForgeSizingMode::Percent) {
            uint32_t p = parentIdx[i];
            float parentW = (p == i) ? rootWidth : compW[p];
            w = (parentW * layout.width.value) / 100.0f;
        }

        if (layout.height.mode == ForgeSizingMode::Fixed) {
            h = layout.height.value;
        } else if (layout.height.mode == ForgeSizingMode::Percent) {
            uint32_t p = parentIdx[i];
            float parentH = (p == i) ? rootHeight : compH[p];
            h = (parentH * layout.height.value) / 100.0f;
        }

        uint32_t childCount = childCounts[i];
        if (childCount == 0) {
            if (layout.width.mode == ForgeSizingMode::FitContent && w == 0.0f) w = padH;
            if (layout.height.mode == ForgeSizingMode::FitContent && h == 0.0f) h = padV;
        } else if (layout.width.mode == ForgeSizingMode::FitContent || layout.height.mode == ForgeSizingMode::FitContent) {
            float childSumMain = 0.0f;
            float childMaxCross = 0.0f;

            uint32_t c = i + 1;
            uint32_t endChild = i + subtreeSizes[i];
            uint32_t directChildren = 0;

            while (c < endChild && c < count) {
                if (parentIdx[c] == i) {
                    float cw = compW[c];
                    float ch = compH[c];
                    const ForgeLayoutConfig& childLayout = layouts[c];
                    float cmX = childLayout.margin.x + childLayout.margin.z;
                    float cmY = childLayout.margin.y + childLayout.margin.w;

                    if (layout.direction == ForgeFlexDirection::Row) {
                        childSumMain += cw + cmX;
                        childMaxCross = std::max(childMaxCross, ch + cmY);
                    } else {
                        childSumMain += ch + cmY;
                        childMaxCross = std::max(childMaxCross, cw + cmX);
                    }
                    ++directChildren;
                }
                c += subtreeSizes[c];
            }

            if (directChildren > 1) {
                childSumMain += (directChildren - 1) * layout.gap;
            }

            if (layout.width.mode == ForgeSizingMode::FitContent) {
                w = (layout.direction == ForgeFlexDirection::Row ? childSumMain : childMaxCross) + padH;
            }
            if (layout.height.mode == ForgeSizingMode::FitContent) {
                h = (layout.direction == ForgeFlexDirection::Row ? childMaxCross : childSumMain) + padV;
            }
        }

        if (i == 0) {
            if (layout.width.mode == ForgeSizingMode::FitContent && w == 0.0f) w = rootWidth;
            if (layout.height.mode == ForgeSizingMode::FitContent && h == 0.0f) h = rootHeight;
            if (layout.width.mode == ForgeSizingMode::Percent) w = rootWidth;
            if (layout.height.mode == ForgeSizingMode::Percent) h = rootHeight;
        }

        compW[i] = w;
        compH[i] = h;
    }
}

void ForgeLayoutEngine::ArrangePass(ForgeStorage& storage, float rootWidth, float rootHeight) noexcept {
    size_t count = storage.Count();
    if (count == 0) return;

    ForgeLayoutArray& arr = storage.Layout();
    const ForgeLayoutConfig* layouts = arr.layouts;
    const uint32_t* parentIdx = arr.parentIndex;
    const uint32_t* childCounts = arr.childCount;
    const uint32_t* subtreeSizes = arr.subtreeSize;
    float* compW = arr.computedWidth;
    float* compH = arr.computedHeight;
    float* compX = arr.computedX;
    float* compY = arr.computedY;
    ForgeCullFlags* cullFlags = arr.cullFlags;
    ForgeRect* clipRects = arr.clipRects;

    compX[0] = 0.0f;
    compY[0] = 0.0f;
    clipRects[0] = ForgeRect{0.0f, 0.0f, rootWidth, rootHeight};

    for (uint32_t i = 0; i < count; ++i) {
        if ((cullFlags[i] & ForgeCullFlags::Offscreen) != ForgeCullFlags::None) {
            uint32_t subSize = subtreeSizes[i];
            if (subSize > 1) {
                i += (subSize - 1);
            }
            continue;
        }

        uint32_t childCount = childCounts[i];
        if (childCount == 0) continue;

        float parentX = compX[i];
        float parentY = compY[i];
        float parentW = compW[i];
        float parentH = compH[i];

        const ForgeLayoutConfig& layout = layouts[i];
        const bool isRow = (layout.direction == ForgeFlexDirection::Row);

        ForgeRect parentClip = clipRects[i];
        if (layout.clipContent) {
            ForgeRect selfRect{parentX, parentY, parentW, parentH};
            parentClip = parentClip.Intersect(selfRect);
        }

        float innerW = std::max(0.0f, parentW - (layout.padding.x + layout.padding.z));
        float innerH = std::max(0.0f, parentH - (layout.padding.y + layout.padding.w));
        uint32_t endChild = i + subtreeSizes[i];

        // Single-pass fast path when justify == Start and no Grow child requires pre-pass.
        if (layout.justify == ForgeJustify::Start && layout.alignment == ForgeAlignment::Start) {
            bool foundGrow = false;
            float curMain = 0.0f;
            uint32_t c = i + 1;
            const float baseX = parentX + layout.padding.x;
            const float baseY = parentY + layout.padding.y;
            const float gap = layout.gap;

            while (c < endChild && c < count) {
                if (parentIdx[c] == i) {
                    const ForgeLayoutConfig& childLayout = layouts[c];
                    const ForgeDimension& mainDim = isRow ? childLayout.width : childLayout.height;
                    if (mainDim.mode == ForgeSizingMode::Grow) {
                        foundGrow = true;
                        break;
                    }
                    float childW = compW[c];
                    float childH = compH[c];
                    float posX, posY;
                    if (isRow) {
                        posX = baseX + curMain + childLayout.margin.x;
                        posY = baseY + childLayout.margin.y;
                        curMain += childW + childLayout.margin.x + childLayout.margin.z + gap;
                    } else {
                        posX = baseX + childLayout.margin.x;
                        posY = baseY + curMain + childLayout.margin.y;
                        curMain += childH + childLayout.margin.y + childLayout.margin.w + gap;
                    }
                    compX[c] = posX;
                    compY[c] = posY;
                    clipRects[c] = parentClip;
                    if (childW > 0.0f && childH > 0.0f) {
                        ForgeRect childBounds{posX, posY, childW, childH};
                        if (!childBounds.Overlaps(parentClip)) {
                            cullFlags[c] = cullFlags[c] | ForgeCullFlags::Offscreen;
                        }
                    }
                }
                c += subtreeSizes[c];
            }
            if (!foundGrow) continue;
        }

        float totalFixedMain = 0.0f;
        float totalGrowWeight = 0.0f;
        uint32_t directChildren = 0;

        uint32_t c = i + 1;
        while (c < endChild && c < count) {
            if (parentIdx[c] == i) {
                const ForgeLayoutConfig& childLayout = layouts[c];
                float cmMain = isRow
                    ? (childLayout.margin.x + childLayout.margin.z)
                    : (childLayout.margin.y + childLayout.margin.w);

                const ForgeDimension& mainDim = isRow ? childLayout.width : childLayout.height;
                if (mainDim.mode == ForgeSizingMode::Grow) {
                    totalGrowWeight += (mainDim.value > 0.0f ? mainDim.value : 1.0f);
                    totalFixedMain += cmMain;
                } else {
                    float measuredMain = isRow ? compW[c] : compH[c];
                    totalFixedMain += measuredMain + cmMain;
                }
                ++directChildren;
            }
            c += subtreeSizes[c];
        }

        float gapTotal = (directChildren > 1) ? (directChildren - 1) * layout.gap : 0.0f;
        float availableMain = isRow ? innerW : innerH;
        float remainingSpace = std::max(0.0f, availableMain - totalFixedMain - gapTotal);

        if (totalGrowWeight > 0.0f && remainingSpace > 0.0f) {
            c = i + 1;
            while (c < endChild && c < count) {
                if (parentIdx[c] == i) {
                    const ForgeLayoutConfig& childLayout = layouts[c];
                    const ForgeDimension& mainDim = isRow ? childLayout.width : childLayout.height;
                    if (mainDim.mode == ForgeSizingMode::Grow) {
                        float weight = (mainDim.value > 0.0f ? mainDim.value : 1.0f);
                        float allocated = (remainingSpace * weight) / totalGrowWeight;
                        if (isRow) {
                            compW[c] = allocated;
                        } else {
                            compH[c] = allocated;
                        }
                    }
                }
                c += subtreeSizes[c];
            }
            remainingSpace = 0.0f;
        }

        float mainOffset = 0.0f;
        float extraSpacing = 0.0f;

        if (layout.justify == ForgeJustify::Center) {
            mainOffset = remainingSpace * 0.5f;
        } else if (layout.justify == ForgeJustify::End) {
            mainOffset = remainingSpace;
        } else if (layout.justify == ForgeJustify::SpaceBetween) {
            if (directChildren > 1) {
                extraSpacing = remainingSpace / static_cast<float>(directChildren - 1);
            }
        } else if (layout.justify == ForgeJustify::SpaceAround) {
            if (directChildren > 0) {
                extraSpacing = remainingSpace / static_cast<float>(directChildren);
                mainOffset = extraSpacing * 0.5f;
            }
        }

        float curMain = mainOffset;
        c = i + 1;

        while (c < endChild && c < count) {
            if (parentIdx[c] == i) {
                const ForgeLayoutConfig& childLayout = layouts[c];
                float childW = compW[c];
                float childH = compH[c];

                if (isRow) {
                    if (layout.alignment == ForgeAlignment::Stretch && childLayout.height.mode != ForgeSizingMode::Fixed) {
                        childH = std::max(0.0f, innerH - (childLayout.margin.y + childLayout.margin.w));
                        compH[c] = childH;
                    }

                    float crossOffset = 0.0f;
                    float availableCross = std::max(0.0f, innerH - (childLayout.margin.y + childLayout.margin.w));
                    if (layout.alignment == ForgeAlignment::Center) {
                        crossOffset = (availableCross - childH) * 0.5f;
                    } else if (layout.alignment == ForgeAlignment::End) {
                        crossOffset = availableCross - childH;
                    }

                    float posX = parentX + layout.padding.x + curMain + childLayout.margin.x;
                    float posY = parentY + layout.padding.y + crossOffset + childLayout.margin.y;

                    compX[c] = posX;
                    compY[c] = posY;
                    clipRects[c] = parentClip;

                    if (childW > 0.0f && childH > 0.0f) {
                        ForgeRect childBounds{posX, posY, childW, childH};
                        if (!childBounds.Overlaps(parentClip)) {
                            cullFlags[c] = cullFlags[c] | ForgeCullFlags::Offscreen;
                        }
                    }

                    curMain += childW + childLayout.margin.x + childLayout.margin.z + layout.gap + extraSpacing;
                } else {
                    if (layout.alignment == ForgeAlignment::Stretch && childLayout.width.mode != ForgeSizingMode::Fixed) {
                        childW = std::max(0.0f, innerW - (childLayout.margin.x + childLayout.margin.z));
                        compW[c] = childW;
                    }

                    float crossOffset = 0.0f;
                    float availableCross = std::max(0.0f, innerW - (childLayout.margin.x + childLayout.margin.z));
                    if (layout.alignment == ForgeAlignment::Center) {
                        crossOffset = (availableCross - childW) * 0.5f;
                    } else if (layout.alignment == ForgeAlignment::End) {
                        crossOffset = availableCross - childW;
                    }

                    float posX = parentX + layout.padding.x + crossOffset + childLayout.margin.x;
                    float posY = parentY + layout.padding.y + curMain + childLayout.margin.y;

                    compX[c] = posX;
                    compY[c] = posY;
                    clipRects[c] = parentClip;

                    if (childW > 0.0f && childH > 0.0f) {
                        ForgeRect childBounds{posX, posY, childW, childH};
                        if (!childBounds.Overlaps(parentClip)) {
                            cullFlags[c] = cullFlags[c] | ForgeCullFlags::Offscreen;
                        }
                    }

                    curMain += childH + childLayout.margin.y + childLayout.margin.w + layout.gap + extraSpacing;
                }
            }
            c += subtreeSizes[c];
        }
    }
}

}
