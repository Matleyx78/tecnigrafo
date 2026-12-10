// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#pragma once

#include "tg/core/document.hpp"
#include "tg/edit/document_tables.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace tg::edit {

struct BlockImport;

/// The only way to modify a document (docs/adr/0005).
///
/// Every change happens inside a named transaction. A committed transaction
/// that changed something becomes one undo step; a rolled back transaction
/// leaves no trace. Undo and redo put entities back with their original
/// identifiers.
///
/// The editor does not own the document, which must outlive it.
class Editor {
public:
    using Listener = std::function<void()>;

    explicit Editor(core::Document& document);

    // Copies would share the document but not the undo history.
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;
    Editor(Editor&&) = delete;
    Editor& operator=(Editor&&) = delete;
    ~Editor() = default;

    [[nodiscard]] const core::Document& document() const { return m_document; }

    /// Opens a transaction. `name` is shown to the user ("Undo Polyline").
    /// Precondition: no transaction is open.
    void beginTransaction(std::string name);

    /// Adds an entity to the document and returns its new identifier.
    /// Precondition: a transaction is open.
    core::EntityId add(core::Entity entity);

    /// Removes the entity with identifier `id`. Returns false, changing
    /// nothing, if the document has no such entity.
    /// Precondition: a transaction is open.
    bool remove(core::EntityId id);

    /// Replaces geometry, preserving identity and data (docs/adr/0031, point 5).
    /// Only the same type or Circle -> Arc is allowed. Returns false without
    /// changes for an absent entity, a forbidden type change or identical data.
    /// Precondition: a transaction is open.
    bool replace(core::EntityId id, core::Entity entity);

    /// Replaces geometry and extras together, as one change of the open
    /// transaction: undo and redo restore both. Keeps identifier, handle, order
    /// and properties. False when the entity does not exist, when both are
    /// equal to the current ones, or when the type would change (as replace()).
    /// Precondition: a transaction is open.
    bool replace(core::EntityId id, core::Entity entity, core::EntityExtras extras);

    /// SPLINEDIT conversion (PT16): keeps the spline's identity, order and
    /// properties. Undo restores the spline and its original extras together.
    bool convertSplineToPolyline(core::EntityId id, core::Polyline polyline,
                                 core::EntityExtras extras);

    /// Adds a derived entity with new identity/order and the source's properties
    /// and extras, except complete 102 groups in beforeEntity (ADR 0031, point 6).
    /// Returns nullopt without changes if source does not exist.
    /// Precondition: a transaction is open.
    std::optional<core::EntityId> addCopy(core::EntityId source, core::Entity entity);

    /// Adds an entity with new identity and order, keeping the properties and
    /// extras of `record` (its id and order are ignored). The extras are kept
    /// as they are: EXPLODE leaves out the 102 groups itself
    /// (docs/tappe/0.8/PT29-explode-blocchi-quote.md, point 3).
    /// Precondition: a transaction is open; isSupported(record.entity).
    core::EntityId addRecord(core::EntityRecord record);

    /// Adds an unhandled entity with new identity and order; the handle in
    /// its group 5 becomes the new one (its id and order are ignored). The
    /// group 5 is the first one before the first group 100; without one, a
    /// group 5 with the new handle goes before every group, which otherwise
    /// stay as they are, in their order.
    /// Precondition: a transaction is open.
    core::EntityId addRaw(core::RawEntity raw);

    /// A position in the open transaction (docs/adr/0031, point 11).
    struct Savepoint {
        std::size_t changes{0};
    };

    /// Precondition: a transaction is open.
    [[nodiscard]] Savepoint savepoint() const;

    /// Reverts changes after mark in reverse order, keeping the transaction open.
    /// Precondition: mark comes from the open transaction.
    void rollbackTo(Savepoint mark);

    /// Changes the properties of an entity.
    /// Returns false without recording a change for rejected or unchanged values.
    /// Precondition: a transaction is open.
    bool setProperties(core::EntityId id, const core::EntityProperties& properties);

    /// Accesses the tables owned by this editor. The reference is valid for
    /// the lifetime of this editor and the component cannot be copied or moved.
    [[nodiscard]] DocumentTables& tables() { return m_tables; }

    /// True if the undo stack is not at the last save or load position, or
    /// LWDISPLAY, the grid settings or ATTDISP differ from those saved.
    [[nodiscard]] bool isModified() const;

    /// Records the current history position, LWDISPLAY, the grid settings
    /// and ATTDISP as saved.
    void markSaved();

    /// Replaces the referenced document, clears history and notifies once.
    /// The new document is not modified: its saved values are its own.
    /// Precondition: no transaction is open.
    void replaceDocument(core::Document document);

    /// Closes the open transaction, keeping its changes. A transaction that
    /// changed something becomes an undo step and clears the redo steps; an
    /// empty one leaves both stacks as they are.
    /// Precondition: a transaction is open.
    void commit();

    /// Closes the open transaction, undoing its changes.
    /// Precondition: a transaction is open.
    void rollback();

    [[nodiscard]] bool inTransaction() const { return m_open.has_value(); }

    /// True if undo() would succeed: there is a step and no open transaction.
    [[nodiscard]] bool canUndo() const;

    /// True if redo() would succeed: there is a step and no open transaction.
    [[nodiscard]] bool canRedo() const;

    /// Name of the most recent undo step, or an empty string if there is none.
    [[nodiscard]] std::string undoName() const;

    /// Name of the most recent redo step, or an empty string if there is none.
    [[nodiscard]] std::string redoName() const;

    /// Names of every undo step, oldest first: the last one is undoName(),
    /// the step undo() would undo. Empty if there is none.
    [[nodiscard]] std::vector<std::string> undoNames() const;

    /// Names of every redo step, the most recently undone last: the last one
    /// is redoName(), the step redo() would redo. Empty if there is none.
    [[nodiscard]] std::vector<std::string> redoNames() const;

    /// Undoes the most recent step. Returns false, changing nothing, if there
    /// is no step or a transaction is open.
    bool undo();

    /// Redoes the most recently undone step. Returns false, changing nothing,
    /// if there is no step or a transaction is open.
    bool redo();

    /// `listener` is called after every commit() and rollback(), even of an
    /// empty transaction, and after every undo() or redo() that succeeded.
    /// An empty function removes the listener.
    void setChangeListener(Listener listener);

private:
    friend class DocumentTables;
    friend bool saveDimStyle(Editor& editor, std::string_view name);
    friend bool putTextStyle(Editor& editor, core::TextStyle style);
    friend core::EntityId addInsert(Editor& editor, core::Insert insert, core::RawGroups specific);
    friend bool applyImport(Editor& editor, BlockImport import, bool redefine);
    friend std::size_t synchronizeInserts(Editor& editor, std::string_view block);

    struct LayerTableChange {
        core::Layer record;
        std::size_t position{0};
    };

    struct LinetypeTableChange {
        core::Linetype record;
        std::size_t position{0};
    };

    /// Only changed group values are stored, never a snapshot of the drawing.
    struct RawValueChange {
        std::optional<core::EntityId> entity;  ///< otherwise a raw section
        std::size_t section{0};
        std::size_t group{0};
        std::string value;
    };

    struct LayerUpdate {
        core::Layer record;
        std::vector<RawValueChange> rawValues;
    };

    struct StyleTableChange {
        std::variant<core::TextStyleTable, core::DimStyleTable> table;
    };

    struct BlockTableChange {
        std::string name;
        std::optional<core::BlockDefinition> definition;
        std::size_t position{0};
    };

    /// One elementary change to the document. While the entity is outside the
    /// document (after an Added change is undone, or a Removed change is
    /// applied) `detached` holds it, so that it can be put back unchanged.
    struct Change {
        enum class Kind : std::uint8_t {
            Added,
            Removed,
            Replaced,
            Units,
            LayerAdded,
            LayerRemoved,
            LinetypeAdded,
            LayerUpdated,
            Properties,
            Current,
            Ltscale,
            StyleTable,
            Block,
            RawAdded
        };

        Kind kind{Kind::Added};
        core::EntityId id;
        std::optional<core::EntityRecord> detached;
        int previousUnits{core::Document::kDefaultUnits};
        int units{core::Document::kDefaultUnits};
        std::variant<std::monostate, LayerTableChange, LinetypeTableChange, LayerUpdate,
                     core::EntityRecord, core::CurrentProperties, core::Entity, double,
                     StyleTableChange, BlockTableChange, core::RawEntity>
            data;
    };

    struct Step {
        std::string name;
        std::vector<Change> changes;
    };

    static bool validProperties(const core::Document& doc,
                                const core::EntityProperties& properties);

    void apply(Change& change);
    void revert(Change& change);
    void notify() const;
    void swapUpdate(Change& change);
    void replaceRecord(const core::EntityRecord& previous, core::Entity entity,
                       core::EntityExtras extras);
    void swapRawValues(std::vector<RawValueChange>& values);

    core::Document& m_document;
    DocumentTables m_tables;
    std::optional<Step> m_open;
    std::vector<Step> m_undo;
    std::vector<Step> m_redo;
    // A discarded redo branch can make the saved position unreachable.
    std::optional<std::size_t> m_savedPosition{0};
    bool m_savedLwdisplay{false};
    core::GridSettings m_savedGrid;
    core::AttributeDisplay m_savedAttributeDisplay{core::AttributeDisplay::Normal};
    Listener m_listener;
};

}  // namespace tg::edit
