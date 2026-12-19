#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <array>
#include <cmath>
#include <map>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr int kDecorationObjectID = ObjectID::SmallDecorativeGear;
    constexpr size_t kMaxDecorations = 300;
    constexpr float kCornerProbe = 4.f;
    constexpr float kDuplicateDistance = 12.f;
    constexpr float kGridSize = 30.f;
    constexpr size_t kMaxIndexedCellsPerBlock = 256;

    struct SolidBlock {
        GameObject* object;
        cocos2d::CCRect bounds;
    };

    using Cell = std::pair<int, int>;
    using SpatialIndex = std::map<Cell, std::vector<size_t>>;

    int gridCoordinate(float coordinate) {
        return static_cast<int>(std::floor(coordinate / kGridSize));
    }

    bool addToSpatialIndex(SpatialIndex& index, size_t blockIndex, const cocos2d::CCRect& bounds) {
        auto minX = gridCoordinate(bounds.getMinX()) - 1;
        auto maxX = gridCoordinate(bounds.getMaxX()) + 1;
        auto minY = gridCoordinate(bounds.getMinY()) - 1;
        auto maxY = gridCoordinate(bounds.getMaxY()) + 1;
        auto width = static_cast<size_t>(maxX - minX + 1);
        auto height = static_cast<size_t>(maxY - minY + 1);
        if (width > kMaxIndexedCellsPerBlock ||
            height > kMaxIndexedCellsPerBlock ||
            width * height > kMaxIndexedCellsPerBlock) {
            return false;
        }

        for (auto x = minX; x <= maxX; ++x) {
            for (auto y = minY; y <= maxY; ++y) {
                index[{x, y}].push_back(blockIndex);
            }
        }
        return true;
    }

    bool isCovered(
        cocos2d::CCPoint point,
        size_t excludedBlock,
        const std::vector<SolidBlock>& blocks,
        const SpatialIndex& index,
        const std::vector<size_t>& oversizedBlocks
    ) {
        auto cell = Cell{gridCoordinate(point.x), gridCoordinate(point.y)};
        auto found = index.find(cell);
        if (found != index.end()) {
            for (auto indexInCell : found->second) {
                if (indexInCell != excludedBlock && blocks[indexInCell].bounds.containsPoint(point)) {
                    return true;
                }
            }
        }

        for (auto indexInCell : oversizedBlocks) {
            if (indexInCell != excludedBlock && blocks[indexInCell].bounds.containsPoint(point)) {
                return true;
            }
        }
        return false;
    }

    bool alreadyDecorated(
        const std::vector<GameObject*>& decorations,
        cocos2d::CCPoint point
    ) {
        auto maxDistanceSquared = kDuplicateDistance * kDuplicateDistance;
        for (auto decoration : decorations) {
            auto delta = decoration->getPosition() - point;
            if (delta.x * delta.x + delta.y * delta.y <= maxDistanceSquared) {
                return true;
            }
        }
        return false;
    }
}

class $modify(AutoDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

        auto menu = this->getChildByID("playback-menu");
        if (!menu) {
            log::error("Auto Deco could not find the editor playback menu.");
            return true;
        }

        auto sprite = ButtonSprite::create(
            "DECO", 40, 0, 0.6f, true, "goldFont.fnt", "GJ_button_01.png", 0.f
        );
        if (!sprite) {
            log::error("Auto Deco could not create its editor button.");
            return true;
        }
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(AutoDecoEditorUI::onAutoDecorate)
        );
        button->setID("auto-deco-button"_spr);
        menu->addChild(button);
        m_uiItems->addObject(button);
        menu->updateLayout();
        return true;
    }

    void onAutoDecorate(CCObject*) {
        if (!m_editorLayer) {
            FLAlertLayer::create("Auto Deco", "No se encontró el editor del nivel.", "OK")->show();
            return;
        }

        auto objects = m_editorLayer->getAllObjects();
        if (!objects) {
            FLAlertLayer::create("Auto Deco", "No se pudieron leer los objetos del nivel.", "OK")->show();
            return;
        }

        std::vector<SolidBlock> blocks;
        std::vector<GameObject*> existingDecorations;
        blocks.reserve(objects->count());

        for (int i = 0; i < objects->count(); ++i) {
            auto object = static_cast<GameObject*>(objects->objectAtIndex(i));
            if (!object) {
                continue;
            }

            if (object->m_objectID == kDecorationObjectID) {
                existingDecorations.push_back(object);
            }
            if (object->m_objectType != GameObjectType::Solid) {
                continue;
            }

            auto bounds = object->getObjectRect();
            if (bounds.size.width <= 0.f || bounds.size.height <= 0.f) {
                continue;
            }
            blocks.push_back({object, bounds});
        }

        if (blocks.empty()) {
            FLAlertLayer::create(
                "Auto Deco",
                "No encontré bloques sólidos para decorar en este nivel.",
                "OK"
            )->show();
            return;
        }

        auto createdObjects = cocos2d::CCArray::create();
        std::vector<GameObject*> createdDecorations;
        createdDecorations.reserve(kMaxDecorations);
        SpatialIndex spatialIndex;
        std::vector<size_t> oversizedBlocks;
        for (size_t i = 0; i < blocks.size(); ++i) {
            if (!addToSpatialIndex(spatialIndex, i, blocks[i].bounds)) {
                oversizedBlocks.push_back(i);
            }
        }
        size_t examinedCorners = 0;
        bool hitLimit = false;
        bool creationFailed = false;

        for (size_t blockIndex = 0; blockIndex < blocks.size(); ++blockIndex) {
            auto const& block = blocks[blockIndex];
            auto const& rect = block.bounds;
            auto corners = std::array<cocos2d::CCPoint, 4>{{
                {rect.getMinX(), rect.getMinY()},
                {rect.getMinX(), rect.getMaxY()},
                {rect.getMaxX(), rect.getMinY()},
                {rect.getMaxX(), rect.getMaxY()},
            }};

            for (size_t cornerIndex = 0; cornerIndex < corners.size(); ++cornerIndex) {
                auto corner = corners[cornerIndex];
                auto isLeft = cornerIndex < 2;
                auto isBottom = cornerIndex % 2 == 0;
                auto xDirection = isLeft ? -1.f : 1.f;
                auto yDirection = isBottom ? -1.f : 1.f;
                auto probe = cocos2d::CCPoint(
                    corner.x + xDirection * kCornerProbe,
                    corner.y + yDirection * kCornerProbe
                );
                auto neighborAlongX = cocos2d::CCPoint(
                    corner.x + xDirection * kCornerProbe,
                    corner.y - yDirection * kCornerProbe
                );
                auto neighborAlongY = cocos2d::CCPoint(
                    corner.x - xDirection * kCornerProbe,
                    corner.y + yDirection * kCornerProbe
                );

                if (isCovered(probe, blockIndex, blocks, spatialIndex, oversizedBlocks) ||
                    isCovered(neighborAlongX, blockIndex, blocks, spatialIndex, oversizedBlocks) ||
                    isCovered(neighborAlongY, blockIndex, blocks, spatialIndex, oversizedBlocks)) {
                    continue;
                }

                ++examinedCorners;
                auto decorationPosition = cocos2d::CCPoint(
                    corner.x + xDirection * 3.f,
                    corner.y + yDirection * 3.f
                );
                if (alreadyDecorated(existingDecorations, decorationPosition) ||
                    alreadyDecorated(createdDecorations, decorationPosition)) {
                    continue;
                }

                if (createdDecorations.size() >= kMaxDecorations) {
                    hitLimit = true;
                    break;
                }

                auto decoration = GameObject::createWithKey(kDecorationObjectID);
                if (!decoration) {
                    log::error("Auto Deco could not create decoration object {}.", kDecorationObjectID);
                    creationFailed = true;
                    break;
                }
                decoration->setPosition(decorationPosition);
                decoration->setScale(0.45f);
                decoration->setColor(ccc3(255, 255, 255));
                m_editorLayer->addObject(decoration);
                createdObjects->addObject(decoration);
                createdDecorations.push_back(decoration);
            }

            if (hitLimit || createdDecorations.size() >= kMaxDecorations) {
                hitLimit = true;
                break;
            }
            if (creationFailed) {
                break;
            }
        }

        if (createdDecorations.empty()) {
            FLAlertLayer::create(
                "Auto Deco",
                creationFailed
                    ? "No se pudieron crear los objetos decorativos."
                    : examinedCorners == 0
                        ? "No encontré esquinas exteriores libres para decorar."
                        : "Las esquinas exteriores ya tienen decoración.",
                "OK"
            )->show();
            return;
        }

        auto undo = UndoObject::create(createdObjects, UndoCommand::Create);
        auto undoFailed = false;
        if (undo) {
            m_editorLayer->addToUndoList(undo);
        } else {
            log::error("Auto Deco created decorations but could not register an undo action.");
            undoFailed = true;
        }

        auto message = fmt::format(
            "Se añadieron {} detalles decorativos.{}{}",
            createdDecorations.size(),
            hitLimit ? "\nSe alcanzó el límite de seguridad de 300 objetos." : "",
            undoFailed ? "\nNo se pudo registrar la acción de deshacer." : ""
        );
        FLAlertLayer::create("Auto Deco", message, "OK")->show();
    }
};
