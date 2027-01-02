# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Tecnigrafo authors
"""Print oracle answers, check declared references and audit written drawings."""

import argparse
from contextlib import redirect_stdout
import io
import math
from pathlib import Path
import re
import sys
import subprocess
import tempfile
import zipfile

import ezdxf
from ezdxf.entities import factory
from ezdxf_attesi import (ACTIVE_STAGE_08_ENTITY_TYPES, DIMSTYLE_FIELDS, ISO_25_DEFAULTS,
                          DrawingAnswers, aci_answer, entity_answer, print_standard_answers)

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "scripts"))

import sorgenti  # noqa: E402


# Quoted text is indivisible: digits inside a text value are never approximate.
TOKEN = re.compile(r'"(?:\\.|[^"\\])*"|[A-Za-z_~][\w~-]*|[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?|[^\s]')
DEFINITION = re.compile(r"(\w+)\s*=\s*(DXF|DWG)\s+source=([a-z0-9-]+)\s*$")
LOCAL_DWG = re.compile(r"\w+\s*=\s*DWG\s+file=")
QUESTION = re.compile(
    r"\?\s*(version|units|count|unhandled|entity|layers|linetypes|blocks|styles|dimstyles"
    r"|generated|grid|attdisp)"
    r"\s+(\w+)(?:\s+([0-9A-Fa-f]+))?\s*->\s*(.*)$")

ACI_QUESTION = re.compile(r"\?\s*aci\s+([+-]?\d+)\s*->\s*(.*)$")


def answer_items(answer):
    """Split lists without treating quoted semicolons as separators."""
    items = [""]
    for token in re.findall(r'"(?:\\.|[^"\\])*"|;|[^";]+', answer):
        if token == ";":
            items.append("")
        else:
            items[-1] += token
    return items


def equal_tokens(expected, actual, absolute, relative):
    left, right = TOKEN.findall(expected), TOKEN.findall(actual)
    if len(left) != len(right):
        return False
    for a, b in zip(left, right):
        if a == b:
            continue
        try:
            x, y = float(a), float(b)
        except ValueError:
            return False
        if not math.isclose(x, y, abs_tol=absolute, rel_tol=relative):
            return False
    return True


def equal_answer(question, expected, actual, absolute, relative):
    if question in {"count", "unhandled", "layers", "linetypes", "blocks", "styles", "dimstyles"}:
        remaining = answer_items(actual)
        for item in answer_items(expected):
            match = next((i for i, value in enumerate(remaining)
                          if equal_tokens(item, value, absolute, relative)), None)
            if match is None:
                return False
            remaining.pop(match)
        return not remaining
    if question == "entity":
        # Derived font geometry is deliberately outside the DXF oracle's scope.
        expected = " ".join(token for token in re.findall(r'[^\s"=]+=(?:"(?:\\.|[^"\\])*"|[^\s]+)|\S+', expected)
                            if not token.startswith("~"))
    return equal_tokens(expected, actual, absolute, relative)


def oracle_source_name(kind, name, source_entries):
    source = source_entries.get(name)
    if kind == "DXF":
        if source and source.get("format") == "dwg":
            raise ValueError(f"{name}: use DWG source= to check its DXF twin")
        return name
    if source is None or source.get("format") != "dwg":
        raise ValueError(f"{name}: no DWG source in the manifests")
    twin = source.get("twin")
    if not isinstance(twin, str) or not twin:
        raise ValueError(f"{name}: DWG source has no DXF twin")
    target = source_entries.get(twin)
    if target is None or target.get("format", "dxf") != "dxf":
        raise ValueError(f"{name}: twin {twin!r} must name an existing DXF source")
    return twin


def check_case(path, sources, source_entries=None):
    lines = path.read_text(encoding="utf-8-sig").splitlines()
    if not lines or lines[0].strip() != "; oracle: ezdxf":
        return 0, 0
    if source_entries is None:
        source_entries = {}
    drawings = {}
    absolute, relative = 1e-9, 0
    checked = 0
    failures = []
    print(f"=== Oracle case: {path.parent} ===")
    for line_number, line in enumerate(lines, 1):
        line = line.strip()
        if not line or line.startswith(";"):
            continue
        try:
            if line.startswith("!tolerance"):
                _, kind, value = line.split()
                value = float(value)
                if not math.isfinite(value) or value < 0:
                    raise ValueError("invalid tolerance")
                if kind == "absolute":
                    absolute = value
                elif kind == "relative":
                    relative = value
                elif kind not in {"channel", "pixels"}:
                    raise ValueError(f"unknown tolerance {kind}")
                continue
            definition = DEFINITION.fullmatch(line)
            if definition:
                name, kind, source = definition.groups()
                if name in drawings:
                    raise ValueError(f"duplicate drawing {name}")
                reference = oracle_source_name(kind, source, source_entries)
                drawings[name] = DrawingAnswers(sources / reference)
                continue
            if LOCAL_DWG.match(line):
                raise ValueError("DWG file= has no DXF twin; use DWG source= with the oracle")
            aci = ACI_QUESTION.fullmatch(line)
            if aci:
                index, expected = aci.groups()
                actual = aci_answer(int(index))
                checked += 1
                if not equal_answer("aci", expected, actual, absolute, relative):
                    failures.append(f"{path}:{line_number}: ? aci {index}\n"
                                    f"  expected: {expected}\n  ezdxf:    {actual}")
                continue
            match = QUESTION.fullmatch(line)
            if not match:
                print(f"{path}:{line_number}: skipped (outside oracle scope): {line}")
                continue
            question, name, handle, expected = match.groups()
            if name not in drawings:
                raise ValueError(f"no oracle source for {name}")
            if (question in {"entity", "generated"}) != (handle is not None):
                raise ValueError(f"invalid oracle question: {line}")
            drawing = drawings[name]
            if question == "entity":
                record = drawing.entities.get(format(int(handle, 16), "X"))
                if record:
                    entity, supported = record
                    if (supported and entity.dxftype() != "LINE"
                            and tuple(entity.dxf.get("extrusion", (0, 0, 1))) == (0, 0, -1)):
                        print(f"{path}:{line_number}: skipped OCS conversion (ADR 0018, point 5)")
                        continue
            actual = drawing.answer(question, handle)
            checked += 1
            if not equal_answer(question, expected, actual, absolute, relative):
                failures.append(f"{path}:{line_number}: {line.split('->', 1)[0].strip()}\n"
                                f"  expected: {expected}\n  ezdxf:    {actual}")
        except (OSError, ValueError, ezdxf.DXFError) as error:
            failures.append(f"{path}:{line_number}: {error}")
    for failure in failures:
        print(failure)
    return checked, len(failures)


def print_source_answers(sources, source_entries):
    twins = {source.get("twin"): name for name, source in source_entries.items()
             if source.get("format") == "dwg" and isinstance(source.get("twin"), str)}
    errors = []
    if not source_entries:
        print("No public sources: nothing to print.")
    for name, source in source_entries.items():
        if source.get("format") == "dwg":
            continue
        print(f"=== ezdxf: {name} ({source['url']}) ===", flush=True)
        if name in twins:
            print(f"; AutoCAD DXF twin of {twins[name]}")
        try:
            DrawingAnswers(sources / name).print_answers()
        except (OSError, ValueError, ezdxf.DXFError) as error:
            errors.append(f"{name}: {error}")
    if errors:
        # Keep failures inside the short CI annotation tail even after a
        # source with hundreds of entity answers.
        print("\n" * 25, end="")
        print("\n".join(errors))
    return len(errors)


def audit_outputs(outputs):
    count = failures = 0
    paths = sorted({p for root in outputs for p in root.rglob("*")
                    if p.is_file() and p.suffix.lower() in {".dxf", ".cadx"}})
    for path in paths:
        count += 1
        try:
            if path.suffix.lower() == ".cadx":
                # The embedded DXF keeps the version read and, before AutoCAD
                # 2007, its code page (ADR 0006, point 3): readfile detects it.
                with zipfile.ZipFile(path) as archive, tempfile.TemporaryDirectory() as folder:
                    drawing = ezdxf.readfile(archive.extract("drawing.dxf", folder))
            else:
                drawing = ezdxf.readfile(path)
            auditor = drawing.audit()
            # Repairs also reveal invalid output, even if no errors remain.
            problems = list(auditor.errors) + list(auditor.fixes)
            if problems:
                failures += 1
                for problem in problems:
                    print(f"{path}: audit {problem.code}: {problem.message}")
            else:
                print(f"{path}: audit OK")
        except (OSError, ValueError, KeyError, zipfile.BadZipFile, ezdxf.DXFError) as error:
            failures += 1
            print(f"{path}: audit failed: {error}")
    print(f"Audit: {count} drawings, {failures} failures.")
    return failures


def self_test():
    """Exercise the oracle in CI without adding or changing reference cases."""
    failures = []

    def record_failure(name, expected, actual):
        failures.append(f"oracle self-test: {name}\n"
                        f"  expected: {expected}\n  actual:   {actual!r}")

    def require(name, expected, actual):
        if actual != expected:
            record_failure(name, repr(expected), actual)

    def require_contains(name, expected, actual, *, present=True):
        if (expected in actual) != present:
            relation = "contains" if present else "omits"
            record_failure(name, f"{relation} {expected!r}", actual)

    def dxf(path, entities, units=None, tables=()):
        header = [(0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"), (1, "AC1015")]
        if units is not None:
            header += [(9, "$INSUNITS"), (70, units)]
        groups = header + [(0, "ENDSEC")]
        if tables:
            groups += [(0, "SECTION"), (2, "TABLES")] + list(tables) + [(0, "ENDSEC")]
        groups += [(0, "SECTION"), (2, "ENTITIES")]
        groups += entities + [(0, "ENDSEC"), (0, "EOF")]
        path.write_text("".join(f"{code}\n{value}\n" for code, value in groups), encoding="utf-8")

    with tempfile.TemporaryDirectory(prefix="tecnigrafo-oracle-") as directory:
        root = Path(directory)
        source = root / "unsupported"
        mirrored = root / "negative-ocs"
        # Handwritten DXF records, not values exported by Tecnigrafo or ezdxf.
        line = [(0, "LINE"), (5, "2F"), (100, "AcDbEntity"), (8, "0"),
                (100, "AcDbLine"), (10, 0), (20, 0), (11, 10), (21, 5)]
        unsupported = [(0, "POINT"), (5, "30"), (100, "AcDbEntity"), (8, "0"),
                       (100, "AcDbPoint"), (10, 3), (20, 4)]
        circle = [(0, "CIRCLE"), (5, "31"), (100, "AcDbEntity"), (8, "0"),
                  (100, "AcDbCircle"), (10, 5), (20, 6), (30, 2), (40, 3),
                  (39, 0.5), (210, 0), (220, 0), (230, -1)]
        dxf(source, line + unsupported)
        dxf(mirrored, circle, units=4)
        properties = root / "properties"
        missing_dimstyle = root / "missing-dimstyle"
        tables = [
            (0, "TABLE"), (2, "LTYPE"), (70, 1),
            (0, "LTYPE"), (5, "40"), (100, "AcDbSymbolTableRecord"),
            (100, "AcDbLinetypeTableRecord"), (2, "DashDot"), (70, 0),
            (3, 'Dash; "dot"'), (72, 65), (73, 4), (40, 5),
            (49, 3), (74, 0), (49, -1), (74, 0),
            (49, 0), (74, 0), (49, -1), (74, 0), (0, "ENDTAB"),
            (0, "TABLE"), (2, "LAYER"), (70, 2),
            (0, "LAYER"), (5, "41"), (100, "AcDbSymbolTableRecord"),
            (100, "AcDbLayerTableRecord"), (2, "0"), (70, 0),
            (62, 7), (6, "Continuous"),
            (0, "LAYER"), (5, "42"), (100, "AcDbSymbolTableRecord"),
            (100, "AcDbLayerTableRecord"), (2, "Walls"), (70, 5),
            (62, -3), (420, 16744448), (6, "DashDot"),
            (370, 50), (290, 0), (0, "ENDTAB"),
        ]
        styled = [(code, "walls" if code == 8 else value) for code, value in line]
        styled[4:4] = [(62, 1), (420, 66051), (6, "dashdot"), (48, 2.5), (370, 35)]
        dxf(properties, styled, tables=tables)
        dimstyle_table = [
            (0, "TABLE"), (2, "DIMSTYLE"), (70, 1),
            (0, "DIMSTYLE"), (105, "50"), (100, "AcDbSymbolTableRecord"),
            (100, "AcDbDimStyleTableRecord"), (2, "EMPTY"), (70, 0),
            (0, "ENDTAB"),
        ]
        dxf(missing_dimstyle, [], tables=dimstyle_table)
        for path in (source, mirrored, properties):
            print(f"=== Handwritten DXF probe: {path.name} ===", flush=True)
            result = subprocess.run(
                [sys.executable, str(Path(__file__).with_name("ezdxf_attesi.py")), str(path)],
                capture_output=True, text=True,
            )
            print(result.stdout, end="")
            require(f"{path.name} standalone probe exit status", 0, result.returncode)
            if result.stderr:
                print(result.stderr, end="", file=sys.stderr)
        drawing = DrawingAnswers(source)
        require('missing INSUNITS must be zero', '0', drawing.answer('units'))
        require('managed count', 'LINE 1', drawing.answer('count'))
        require('unsupported count', 'POINT 1', drawing.answer('unhandled'))
        require('handle lookup', 'unhandled POINT', drawing.answer('entity', '0030'))
        require('missing handle', 'none', drawing.answer('entity', 'FF'))
        require('negative OCS must stay raw',
                'CIRCLE center=5,6 radius=3 z=2 thickness=0.5 extrusion=0,0,-1',
                DrawingAnswers(mirrored).answer('entity', '31'))

        require('do not invent missing layers', 'none', drawing.answer('layers'))
        require('do not invent missing linetypes', 'none', drawing.answer('linetypes'))
        styled_drawing = DrawingAnswers(properties)
        require('missing DIMSTYLE groups use AutoCAD DXF defaults',
                ('"EMPTY" DIMASZ:0.18 DIMCEN:0.09 DIMDEC:4 DIMDSEP:46 '
                 'DIMEXE:0.18 DIMEXO:0.0625 DIMGAP:0.09 DIMTAD:0 DIMTIH:1 '
                 'DIMTOH:1 DIMTXT:0.18 DIMZIN:0'),
                DrawingAnswers(missing_dimstyle).answer('dimstyles'))
        expected_layers = ('"0" color=7 linetype="Continuous" lineweight=default; '
                           '"Walls" color=255,128,0 linetype="DashDot" '
                           'lineweight=0.50 off frozen locked noplot')
        expected_linetypes = ('"DashDot" pattern=3,-1,0,-1 '
                              'description="Dash; \\"dot\\""')
        expected_entity = ('LINE start=0,0 end=10,5 layer="Walls" color=1,2,3 '
                           'linetype="DashDot" ltscale=2.5 lineweight=0.35')
        require('layer fields and states', expected_layers, styled_drawing.answer('layers'))
        require('signed pattern and quotes', expected_linetypes, styled_drawing.answer('linetypes'))
        require('entity properties, table spelling and RGB precedence',
                expected_entity,
                styled_drawing.answer('entity', '2F'))
        raw_entity = styled_drawing.entities["2F"][0]
        for index, expected in ((0, "byblock"), (1, "1"), (256, "bylayer")):
            raw_entity.dxf.discard("true_color")
            raw_entity.dxf.color = index
            written = styled_drawing.answer("entity", "2F")
            field = f"color={expected}" if index != 256 else "color="
            require_contains(f"entity color {index}", field, written, present=index != 256)
        for weight, expected in ((0, "0"), (-2, "byblock"), (-3, "default"), (-1, None)):
            raw_entity.dxf.lineweight = weight
            written = styled_drawing.answer("entity", "2F")
            field = f"lineweight={expected}" if expected else "lineweight="
            require_contains(f"entity lineweight {weight}", field, written, present=bool(expected))
        raw_entity.dxf.layer = "0"
        raw_entity.dxf.linetype = "BYLAYER"
        raw_entity.dxf.ltscale = 1
        require('all default entity properties must be omitted',
                'LINE start=0,0 end=10,5',
                styled_drawing.answer('entity', '2F'))
        for name in ("ByBlock", "BYLAYER", "Continuous"):
            styled_drawing.linetypes.append(factory.new("LTYPE", dxfattribs={"name": name}))
        require('omit built-in types', expected_linetypes, styled_drawing.answer('linetypes'))
        styled_drawing.linetypes[0].pattern_tags.tags.clear()
        require('empty pattern is continuous',
                '"DashDot" pattern=continuous description="Dash; \\"dot\\""',
                styled_drawing.answer('linetypes'))
        require("ACI endpoints", ("255,0,0", "255,255,255"), (aci_answer(1), aci_answer(255)))
        with redirect_stdout(io.StringIO()) as standard:
            print_standard_answers()
        standard_lines = standard.getvalue().splitlines()
        require("one standard heading and all 255 ACI answers",
                (256, ["=== ezdxf: standard ==="]), (len(standard_lines), standard_lines[:1]))
        for index, output in enumerate(standard_lines[1:], 1):
            require(f"standard ACI output {index}", f"? aci {index} -> {aci_answer(index)}", output)
        for index in (0, 256):
            try:
                answer = aci_answer(index)
            except ValueError:
                pass
            else:
                require(f"invalid ACI index {index}", "ValueError", answer)

        # A drawing written by ezdxf exercises every stage 0.8 answer family.
        stage = root / "stage-0.8.dxf"
        document = ezdxf.new("R2018")
        for name in DIMSTYLE_FIELDS:
            document.dimstyles.get("Standard").dxf.set(name, ISO_25_DEFAULTS[name])
        document.dimstyles.new("ISO-25", dxfattribs={
            name: ISO_25_DEFAULTS[name] for name in DIMSTYLE_FIELDS
        })
        block = document.blocks.new("TAGGED", base_point=(1, 2))
        attdef = block.add_attdef("CODE", insert=(0, 0), height=1.8, text="N")
        block_line = block.add_line((0, 0), (4, 0), dxfattribs={"color": 0})
        model = document.modelspace()
        insert = model.add_blockref("TAGGED", (10, 20))
        insert.add_attrib("CODE", "A1", insert=(10, 20), dxfattribs={"height": 1.8})
        insert.add_attrib("HIDDEN", "secret", insert=(10, 20),
                          dxfattribs={"height": 1.8, "flags": 1})
        insert.dxf.color = 3
        solid = model.add_solid([(0, 0), (2, 0), (0, 1), (2, 1)])
        mtext = model.add_mtext("first\\Psecond", dxfattribs={"insert": (0, 5),
                                                               "char_height": 2.5,
                                                               "width": 20})
        model.add_mtext("downward", dxfattribs={"insert": (0, 6),
                                                "char_height": 2.5,
                                                "extrusion": (0, 0, -1)})
        dimension = model.add_linear_dim(base=(0, 8), p1=(0, 0), p2=(5, 0),
                                         dimstyle="ISO-25")
        dimension.render()
        # AutoCAD always writes group 42; ezdxf's renderer leaves it out.
        dimension.dimension.dxf.actual_measurement = 5
        hatch = model.add_hatch(color=2)
        hatch.paths.add_polyline_path([(0, 0), (5, 0), (5, 5), (0, 5)],
                                      is_closed=True)
        document.saveas(stage)
        stage_answers = DrawingAnswers(stage, set())
        solid_answers = DrawingAnswers(stage, {"SOLID"})
        require_contains('inactive stage SOLID is not managed',
                         'SOLID 1',
                         stage_answers.answer('count'), present=False)
        require_contains('inactive stage SOLID is unhandled',
                         'SOLID 1',
                         stage_answers.answer('unhandled'))
        require_contains('active stage SOLID is managed', 'SOLID 1', solid_answers.answer('count'))
        require_contains('active stage SOLID is not unhandled',
                         'SOLID 1',
                         solid_answers.answer('unhandled'), present=False)
        require_contains('other stage types remain unhandled',
                         'MTEXT 2',
                         solid_answers.answer('unhandled'))
        require_contains('other stage types remain unhandled',
                         'HATCH 1',
                         solid_answers.answer('unhandled'))

        mtext_answers = DrawingAnswers(stage, {"MTEXT"})
        require_contains('upward MTEXT is managed', 'MTEXT 1', mtext_answers.answer('count'))
        require_contains('downward MTEXT is unhandled',
                         'MTEXT 1',
                         mtext_answers.answer('unhandled'))

        insert_answers = DrawingAnswers(stage, {"ATTRIB", "INSERT"})
        for question in ("count", "unhandled"):
            require_contains(f'inactive linked ATTRIB is absent from {question}',
                             'ATTRIB',
                             stage_answers.answer(question), present=False)
        require_contains('active linked ATTRIB is managed',
                         'ATTRIB 2',
                         insert_answers.answer('count'))
        require_contains('active managed ATTRIB is not unhandled',
                         'ATTRIB',
                         insert_answers.answer('unhandled'), present=False)
        attribute_handle = insert.attribs[0].dxf.handle
        attribute_answer = stage_answers.answer("entity", attribute_handle)
        require("inactive linked ATTRIB keeps its entity answer",
                "ATTRIB owner=", attribute_answer[:len("ATTRIB owner=")])
        require('activating ATTRIB must not change its entity answer',
                insert_answers.answer('entity', attribute_handle),
                stage_answers.answer('entity', attribute_handle))

        unchanged_questions = ("version", "units", "layers", "linetypes", "blocks",
                               "styles", "dimstyles")
        for question in unchanged_questions:
            require(f'activating SOLID must not change {question}',
                    solid_answers.answer(question),
                    stage_answers.answer(question))
        for handle, (entity, _) in stage_answers.entities.items():
            require(f"activating SOLID must not change entity {handle}",
                    solid_answers.answer('entity', handle),
                    stage_answers.answer('entity', handle))
            if entity.dxftype() in {"INSERT", "DIMENSION"}:
                require(f"activating SOLID must not change generated geometry for {handle}",
                        solid_answers.answer('generated', handle),
                        stage_answers.answer('generated', handle))
        attribute = insert.attribs[0]
        expected_entities = {
            solid.dxf.handle: "SOLID vertex=0,0 vertex=2,0 vertex=0,1 vertex=2,1",
            mtext.dxf.handle: ('MTEXT insertion=0,5 height=2.5 width=20 attachment=top-left '
                               'rotation=0 style="Standard" value="first\\\\Psecond"'),
            dimension.dimension.dxf.handle: ('DIMENSION kind=linear style="ISO-25" '
                                              'origin1=0,0 origin2=5,0 line-point=0,8 rotation=0 '
                                              'text-point=2.5,9.875 measurement=5 text="<>"'),
            hatch.dxf.handle: ('HATCH pattern="SOLID" solid=yes angle=0 scale=1 islands=normal '
                               'loop=external+polyline vertex=0,0 vertex=5,0 vertex=5,5 '
                               'vertex=0,5 color=2'),
            attribute.dxf.handle: (f'ATTRIB owner={int(insert.dxf.handle, 16)} position=10,20 '
                                   'alignment-point=0,0 height=1.8 rotation=0 width-factor=1 '
                                   'oblique=0 style="Standard" mirror-x=no mirror-y=no '
                                   'horizontal=left vertical=baseline value="A1" tag="CODE"'),
        }
        for handle, expected in expected_entities.items():
            require(f'complete {expected.split()[0]} entity answer',
                    expected,
                    stage_answers.answer('entity', handle))
        expected_attdef = ('ATTDEF position=0,0 alignment-point=0,0 height=1.8 rotation=0 '
                           'width-factor=1 oblique=0 style="Standard" mirror-x=no mirror-y=no '
                           'horizontal=left vertical=baseline value="N" tag="CODE" prompt=""')
        require('complete ATTDEF entity answer', expected_attdef, entity_answer(attdef))
        expected_blocks = (f'"TAGGED" base=1,2; "TAGGED" {attdef.dxf.handle} {expected_attdef}; '
                           f'"TAGGED" {block_line.dxf.handle} LINE start=0,0 end=4,0 color=byblock')
        # Rendering the dimension adds ezdxf's arrow block; check TAGGED rows only.
        tagged_rows = "; ".join(row.strip()
                                for row in answer_items(stage_answers.answer("blocks"))
                                if row.strip().startswith('"TAGGED" '))
        require('complete block rows', expected_blocks, tagged_rows)
        require('complete STYLE rows',
                '"Standard" font="txt" height=0 width-factor=1 oblique=0 backwards=no upside-down=no',
                stage_answers.answer('styles'))
        require('complete DIMSTYLE rows', '"Standard"; "ISO-25"', stage_answers.answer('dimstyles'))
        require('complete INSERT generated answer with effective properties',
                ('LINE start=9,18 end=13,18 color=0,255,0; '
                 'TEXT position=10,20 alignment-point=0,0 height=1.8 rotation=0 '
                 'width-factor=1 oblique=0 style="Standard" mirror-x=no mirror-y=no '
                 'horizontal=left vertical=baseline value="A1"'),
                stage_answers.answer('generated', insert.dxf.handle))
        require('out-of-scope DIMENSION has no generated answer',
                'none',
                stage_answers.answer('generated', dimension.dimension.dxf.handle))
        with redirect_stdout(io.StringIO()) as generated_log:
            stage_answers.print_answers()
        outside = (f"; generated {dimension.dimension.dxf.handle}: "
                   "outside oracle scope (INSERT,MTEXT,POINT)")
        require_contains('complete outside-oracle-scope log row',
                         outside,
                         generated_log.getvalue().splitlines())

        insert.attribs[0].dxf.extrusion = (1, 0, 0)
        document.saveas(stage)
        unsupported_attribute_answers = DrawingAnswers(stage, {"ATTRIB", "INSERT"})
        require_contains('every ATTRIB of an unhandled INSERT is unhandled',
                         'ATTRIB 2',
                         unsupported_attribute_answers.answer('unhandled'))
        require_contains('no ATTRIB of an unhandled INSERT is managed',
                         'ATTRIB',
                         unsupported_attribute_answers.answer('count'), present=False)
        require('an ATTRIB of an unhandled INSERT is unhandled',
                'unhandled ATTRIB',
                unsupported_attribute_answers.answer('entity', insert.attribs[1].dxf.handle))

        exclusions = root / "stage-0.8-exclusions.dxf"
        excluded_document = ezdxf.new("R2018")
        excluded_model = excluded_document.modelspace()
        missing_insert = excluded_model.add_blockref("MISSING", (0, 0))
        bad_block = excluded_document.blocks.new("BAD_ATTRIBUTE")
        bad_block.add_attdef("BAD", insert=(0, 0), height=1)
        bad_insert = excluded_model.add_blockref("BAD_ATTRIBUTE", (0, 0))
        bad_insert.add_attrib("BAD", "x", insert=(0, 0),
                              dxfattribs={"height": 1, "extrusion": (1, 0, 0)})
        missing_dimension = excluded_model.add_linear_dim(base=(0, 2), p1=(0, 0), p2=(1, 0))
        excluded_document.saveas(exclusions)
        exclusion_answers = DrawingAnswers(exclusions, {"ATTRIB", "INSERT", "DIMENSION"})
        for handle, kind in ((missing_insert.dxf.handle, "INSERT"),
                             (bad_insert.dxf.handle, "INSERT"),
                             (missing_dimension.dimension.dxf.handle, "DIMENSION")):
            require(f'excluded {kind} remains unhandled',
                    f'unhandled {kind}',
                    exclusion_answers.answer('entity', handle))

        effective = root / "stage-0.8-effective.dxf"
        effective_document = ezdxf.new("R2018")
        effective_document.layers.new("RED", dxfattribs={"color": 1})
        effective_document.layers.new("BLUE", dxfattribs={"color": 5})
        effective_block = effective_document.blocks.new("BYBLOCK")
        effective_block.add_line((0, 0), (1, 0),
                                 dxfattribs={"layer": "RED", "color": 0})
        effective_insert = effective_document.modelspace().add_blockref(
            "BYBLOCK", (0, 0), dxfattribs={"layer": "BLUE", "color": 256})
        effective_document.saveas(effective)
        effective_answers = DrawingAnswers(effective, {"INSERT"})
        require("ByBlock uses the owner's effective layer color",
                'LINE start=0,0 end=1,0 color=0,0,255',
                effective_answers.answer('generated', effective_insert.dxf.handle))
        effective_insert.dxf.color = 0
        effective_document.saveas(effective)
        require('ByBlock in a ByBlock owner is color 7',
                'LINE start=0,0 end=1,0',
                DrawingAnswers(effective, {'INSERT'}).answer('generated', effective_insert.dxf.handle))
        effective_insert.dxf.color = 256
        effective_document.layers.get("BLUE").off()
        effective_document.saveas(effective)
        require('an owner on an off layer generates no shapes',
                'none',
                DrawingAnswers(effective, {'INSERT'}).answer('generated', effective_insert.dxf.handle))
        effective_document.layers.get("BLUE").on()
        effective_document.layers.get("BLUE").freeze()
        effective_document.saveas(effective)
        require('an owner on a frozen layer generates no shapes',
                'none',
                DrawingAnswers(effective, {'INSERT'}).answer('generated', effective_insert.dxf.handle))

        # The original owner, paper-space flag and degenerate values must survive
        # ezdxf's document layout binding and affect classification.
        classified = root / "classification"
        paper = [(67, 1)]
        owner = [(330, "FFFF")]
        dxf(classified, line[:3] + paper + line[3:] +
            [(code, "32" if code == 5 else value) for code, value in line[:2]] + owner + line[2:] +
            [(code, "33" if code == 5 else 0 if code == 40 else value) for code, value in circle])
        classification = DrawingAnswers(classified)
        require('unhandled classification', 'none', classification.answer('count'))
        require('unhandled details', 'CIRCLE 1; LINE 2', classification.answer('unhandled'))

        grid_file = root / "custom-grid"
        grid_document = ezdxf.new("R2018")
        viewport = grid_document.viewports.get("*Active")[0]
        viewport.dxf.update({
            "grid_on": 0, "snap_on": 1, "grid_spacing": (0, 0), "snap_spacing": (2.5, 4),
            "snap_base": (-1.5, 2), "unknown1": 6, "major_grid_lines": 7,
            "ucs_icon": 1, "snap_rotation": 22.5, "snap_style": 1,
        })
        grid_document.viewports.add("*ACTIVE")
        grid_document.header["$ATTMODE"] = 2
        grid_document.saveas(grid_file)
        attdisp_file = root / "hidden-attributes"
        attdisp_document = ezdxf.new("R2018")
        attdisp_document.viewports.delete_config("*Active")
        attdisp_document.viewports.add("Named")
        attdisp_document.header["$ATTMODE"] = 0
        attdisp_document.saveas(attdisp_file)

        default_grid = ("grid=on snap=off grid-unit=10,10 snap-unit=10,10 snap-base=0,0 "
                        "display=3 major=5 ucsicon=3 snap-angle=0 snap-style=0")
        custom_grid = ("grid=off snap=on grid-unit=0,0 snap-unit=2.5,4 snap-base=-1.5,2 "
                       "display=6 major=7 ucsicon=1 snap-angle=22.5 snap-style=1")
        settings_probes = [(grid_file, custom_grid, "on"), (attdisp_file, default_grid, "off"),
                           (source, default_grid, "normal")]
        settings_case_lines = ["; oracle: ezdxf"]
        for index, (path, expected_grid, expected_attdisp) in enumerate(settings_probes):
            name = f"D{index}"
            settings_case_lines.append(f"{name} = DXF source={path.name}")
            with redirect_stdout(io.StringIO()) as output:
                DrawingAnswers(path).print_answers(name)
            for question, expected in (("grid", expected_grid), ("attdisp", expected_attdisp)):
                row = f"? {question} {name} -> {expected}"
                require_contains(f"{path.name} prints {question}", row, output.getvalue().splitlines())
                settings_case_lines.append(row)

        case = root / "cases/probe/domande.tgq"
        case.parent.mkdir(parents=True)
        case.write_text("\n".join(settings_case_lines) + "\n", encoding="utf-8")
        require("drawing settings case comparison", (6, 0), check_case(case, root))

        curves = root / "stage-082-curves"
        curve_document = ezdxf.new("R2018")
        model = curve_document.modelspace()
        control = [(0, 0), (1, 2), (3, 2), (4, 0)]
        knots = [0, 0, 0, 0, 1, 1, 1, 1]

        def spline(layout, flags=0, vertices=None, weights=(), degree=3, **attributes):
            entity = layout.add_spline(degree=degree, dxfattribs={
                "flags": flags, "knot_tolerance": 1e-9, **attributes,
            })
            entity.control_points = control if vertices is None else vertices
            entity.knots = knots
            entity.weights = weights
            return entity

        def fit_spline(layout):
            entity = spline(layout, flags=1024 | 32 | 8, start_tangent=(0, 1),
                            end_tangent=(1, 0), knot_tolerance=2e-9,
                            control_point_tolerance=3e-10, fit_tolerance=4e-10)
            entity.fit_points = [(0, 0), (2, 1.5), (4, 0)]
            return entity

        knot_fields = "knots=0;0;0;0;1;1;1;1"
        control_fields = "control=0,0 control=1,2 control=3,2 control=4,0"
        base_spline = f"SPLINE degree=3 closed=no {knot_fields} {control_fields}"
        fit_fields = ("fit=0,0 fit=2,1.5 fit=4,0 start-tangent=0,1 end-tangent=1,0 "
                      "knot-tolerance=2e-09 control-tolerance=3e-10 fit-tolerance=4e-10")
        high_degree = spline(model, degree=11, vertices=[(x, x % 2) for x in range(12)])
        high_degree.knots = [0] * 12 + [1] * 12
        spline_probes = {
            "cubic control points": (spline(model), base_spline),
            "rational": (spline(model, flags=4, weights=[1, 2, 2, 1]),
                         f"SPLINE degree=3 closed=no rational=yes {knot_fields} "
                         "control=0,0 weight=1 control=1,2 weight=2 "
                         "control=3,2 weight=2 control=4,0 weight=1"),
            "fit data": (fit_spline(model),
                         f"SPLINE degree=3 closed=no method=fit knots-from=chord "
                         f"{knot_fields} {control_fields} {fit_fields}"),
            "closed and periodic": (spline(model, flags=1 | 2 | 8, vertices=control[:3] + [(0, 0)]),
                                    f"SPLINE degree=3 closed=yes periodic=yes {knot_fields} "
                                    "control=0,0 control=1,2 control=3,2 control=0,0"),
            "constant nonzero Z": (spline(model, extrusion=(0, 0, 1),
                                          vertices=[(x, y, 7) for x, y in control]),
                                   base_spline + " z=7"),
            "raw flags and implicit weights": (spline(model, flags=4 | 16 | 64 | 1024),
                                               "SPLINE degree=3 closed=no rational=yes linear=yes "
                                               f"method=fit knots-from=square-root {knot_fields} "
                                               "control=0,0 weight=1 control=1,2 weight=1 "
                                               "control=3,2 weight=1 control=4,0 weight=1"),
            "negative normal": (spline(model, extrusion=(0, 0, -1)), "unhandled SPLINE"),
            "inexact normal": (spline(model, extrusion=(1e-13, 0, 1)), "unhandled SPLINE"),
            "degree above ten": (high_degree, "unhandled SPLINE"),
            "different control Z": (spline(model, vertices=control[:3] + [(4, 0, 1)]),
                                    "unhandled SPLINE"),
            "nonplanar tangent": (spline(model, end_tangent=(1, 0, 1)), "unhandled SPLINE"),
            "incomplete weights": (spline(model, weights=[1, 2]), "unhandled SPLINE"),
            "nonpositive weight": (spline(model, weights=[1, 2, 0, 1]), "unhandled SPLINE"),
        }
        for label, bad_knots in (("too few knots", knots[:-1]),
                                 ("decreasing knots", [0, 0, 0, 1, 0, 1, 1, 1]),
                                 ("empty knot domain", [0] * 8),
                                 ("nonfinite knot", knots[:-1] + [math.inf])):
            entity = spline(model)
            entity.knots = bad_knots
            spline_probes[label] = (entity, "unhandled SPLINE")
        fit_off_plane = spline(model)
        fit_off_plane.fit_points = [(0, 0, 1)]
        spline_probes["different fit Z"] = (fit_off_plane, "unhandled SPLINE")

        ellipse_hatch = model.add_hatch(color=2)
        ellipse_path = ellipse_hatch.paths.add_edge_path()
        ellipse_path.add_ellipse((5, 6), (4, 0), 0.5, 90, 180, ccw=False)
        ellipse_path.add_line((1, 6), (5, 8))
        ellipse_hatch.paths.add_edge_path().add_ellipse((5, 6), (2, 0), 0.5)
        spline_hatch = model.add_hatch(color=3)
        spline_path = spline_hatch.paths.add_edge_path()
        spline_path.add_spline(control_points=control, knot_values=knots, weights=[1, 2, 2, 1],
                               periodic=1, fit_points=[(0, 0), (2, 1.5), (4, 0)],
                               start_tangent=(0, 1), end_tangent=(1, 0))
        spline_path.add_line((4, 0), (0, 0))
        hatch_prefix = 'HATCH pattern="SOLID" solid=yes angle=0 scale=1 islands=normal loop=external+edges'
        hatch_probes = {
            ellipse_hatch.dxf.handle: (hatch_prefix + " ellipse=5,6;4,0;0.5;90;180 line=1,6;5,8"
                                       " loop=external+edges ellipse=5,6;2,0;0.5 color=2"),
            spline_hatch.dxf.handle: (hatch_prefix + " spline=degree:3;knots:0/0/0/0/1/1/1/1;"
                                      "control:0,0/1,2/3,2/4,0;weights:1/2/2/1;periodic:yes;"
                                      "fit:0,0/2,1.5/4,0;start-tangent:0,1;end-tangent:1,0"
                                      " line=4,0;0,0 color=3"),
        }
        block = curve_document.blocks.new("CURVE")
        fit_spline(block)
        uniform = model.add_blockref("CURVE", (10, 20), dxfattribs={"xscale": 2, "yscale": 2})
        stretched = model.add_blockref("CURVE", (10, 20), dxfattribs={"xscale": 2, "yscale": 3})
        autocad_block = curve_document.blocks.new("AUTOCAD_CURVE")
        autocad_spline = fit_spline(autocad_block)
        autocad_uniform = model.add_blockref(
            "AUTOCAD_CURVE", (10, 20),
            dxfattribs={"xscale": 2, "yscale": 2, "zscale": 2})
        uniform_expected = ("SPLINE degree=3 closed=no method=fit knots-from=chord "
                            "knots=0;0;0;0;2;2;2;2 control=10,20 control=12,24 "
                            "control=16,24 control=18,20 fit=10,20 fit=14,23 fit=18,20 "
                            "start-tangent=0,1 end-tangent=1,0 knot-tolerance=2e-09 "
                            "control-tolerance=3e-10 fit-tolerance=4e-10")
        generated_probes = {
            uniform.dxf.handle: uniform_expected,
            stretched.dxf.handle: (f"SPLINE degree=3 closed=no {knot_fields} control=10,20 "
                                    "control=12,26 control=16,26 control=18,20 "
                                    "knot-tolerance=2e-09 control-tolerance=3e-10"),
            autocad_uniform.dxf.handle: uniform_expected,
        }
        curve_document.saveas(curves)
        # ezdxf omits the default normal; AutoCAD writes it explicitly in block splines.
        curve_text = curves.read_text(encoding="utf-8")
        handle_marker = f"\n  5\n{autocad_spline.dxf.handle}\n"
        before_handle, found_handle, after_handle = curve_text.partition(handle_marker)
        require("AUTOCAD block SPLINE handle", handle_marker, found_handle)
        spline_marker = "100\nAcDbSpline\n"
        before_spline, marker, after = after_handle.partition(spline_marker)
        require("AUTOCAD block SPLINE marker", spline_marker, marker)
        curves.write_text(before_handle + found_handle + before_spline + marker
                          + "210\n0.0\n220\n0.0\n230\n1.0\n" + after,
                          encoding="utf-8")
        inactive_spline_curves = DrawingAnswers(curves, ACTIVE_STAGE_08_ENTITY_TYPES - {"SPLINE"})
        active_curves = DrawingAnswers(curves, {"HATCH", "INSERT", "SPLINE"}, curved_hatch_edges=True)
        require("inactive SPLINE curve count", "INSERT 3", inactive_spline_curves.answer("count"))
        require("inactive SPLINE unhandled curve count", "HATCH 2; SPLINE 18",
                inactive_spline_curves.answer("unhandled"))
        require("active curve count", "HATCH 2; INSERT 3; SPLINE 6", active_curves.answer("count"))
        require("active unhandled curve count", "SPLINE 12", active_curves.answer("unhandled"))
        for name, (entity, expected) in spline_probes.items():
            require(f"{name} SPLINE entity", expected,
                    inactive_spline_curves.answer("entity", entity.dxf.handle))
        for handle, expected in hatch_probes.items():
            require(f"inactive curved HATCH {handle}", "unhandled HATCH",
                    inactive_spline_curves.answer("entity", handle))
            require(f"active curved HATCH {handle}", expected, active_curves.answer("entity", handle))

        curve_case = ["; oracle: ezdxf", f"D = DXF source={curves.name}"]
        with redirect_stdout(io.StringIO()) as generated_log:
            inactive_spline_curves.print_answers()
        printed = generated_log.getvalue().splitlines()
        for handle, expected in generated_probes.items():
            require(f"complete generated SPLINE {handle}", expected,
                    inactive_spline_curves.answer("generated", handle))
            require(f"active SPLINE does not change generated {handle}", expected,
                    active_curves.answer("generated", handle))
            row = f"? generated D {handle} -> {expected}"
            require_contains(f"copyable generated SPLINE {handle}", row, printed)
            curve_case.append(row)
        case.write_text("\n".join(curve_case) + "\n", encoding="utf-8")
        require("generated SPLINE case comparison", (3, 0), check_case(case, root))

        case.write_text(
            "; oracle: ezdxf\n!tolerance absolute -1\n? grid MISSING -> none\n"
            "? aci 0 -> none\n? aci 1 -> 255,0,0\n", encoding="utf-8")
        with redirect_stdout(io.StringIO()):
            result = check_case(case, root)
        require("invalid case lines do not stop later questions", (1, 3), result)

        prefix = "; oracle: ezdxf\nD = DXF source=unsupported\n"
        case.write_text(prefix + "? count D -> LINE 1\n? entity D 2f -> LINE start=0,0 end=10,5\n"
                        "? roundtrip D -> identical\n", encoding="utf-8")
        require('matching case and unsupported question', (2, 0), check_case(case, root))

        entries = {
            "binary-drawing": {"format": "dwg", "twin": "unsupported",
                               "url": "https://example.invalid/probe.dwg"},
            "unsupported": {"url": "https://example.invalid/twin.dxf"},
        }
        (root / "binary-drawing").write_bytes(b"AC1032\x00\x80\xff")
        questions = ("? version D -> AC1015\n? count D -> LINE 1\n"
                     "? entity D 2f -> LINE start=0,0 end=10,5\n"
                     "? twin D -> ignored\n? versions D -> ignored\n"
                     "? recode D -> ignored\n? raw D -> ignored\n")
        case.write_text(prefix + questions, encoding="utf-8")
        dxf_result = check_case(case, root, entries)
        require("DXF source answers", (3, 0), dxf_result)
        case.write_text("; oracle: ezdxf\nD = DWG source=binary-drawing\n" + questions,
                        encoding="utf-8")
        require("DWG answers match the handwritten DXF twin", dxf_result,
                check_case(case, root, entries))

        for definition, metadata, expected in (
            ("DWG source=binary-drawing", {"format": "dwg"}, "DWG source has no DXF twin"),
            ("DWG source=binary-drawing", {"format": "dwg", "twin": "unknown"},
             "twin 'unknown' must name an existing DXF source"),
            ("DWG source=binary-drawing", {"format": "dwg", "twin": "binary-drawing"},
             "twin 'binary-drawing' must name an existing DXF source"),
            ("DWG source=unknown", {}, "no DWG source in the manifests"),
            ("DWG file=local.dwg", {}, "DWG file= has no DXF twin"),
            ("DXF source=binary-drawing", {"format": "dwg"}, "use DWG source="),
        ):
            case.write_text(f"; oracle: ezdxf\nD = {definition}\n", encoding="utf-8")
            with redirect_stdout(io.StringIO()) as diagnostic:
                result = check_case(case, root, {**entries, "binary-drawing": metadata})
            require(f"{definition}: {expected}", (0, 1), result)
            require_contains(f"{definition} diagnostic", f"{case}:2:", diagnostic.getvalue())
            require_contains(f"{definition} error", expected, diagnostic.getvalue())
        with redirect_stdout(io.StringIO()) as source_log:
            result = print_source_answers(root, entries)
        require("printing sources with a DWG", 0, result)
        require_contains("DWG source heading is skipped", "=== ezdxf: binary-drawing",
                         source_log.getvalue(), present=False)
        require_contains("DXF heading names its DWG",
                         "=== ezdxf: unsupported (https://example.invalid/twin.dxf) ===\n"
                         "; AutoCAD DXF twin of binary-drawing\n", source_log.getvalue())
        require_contains("DXF twin still prints answers", "? count D -> LINE 1",
                         source_log.getvalue())

        case.write_text(prefix + "!tolerance absolute 0.01\n"
                        "? entity D 2F -> LINE start=0,0 end=10.005,5\n"
                        "!tolerance absolute 0\n? entity D 2F -> LINE start=0,0 end=10.005,5\n",
                        encoding="utf-8")
        with redirect_stdout(io.StringIO()) as diagnostic:
            require('per-line tolerances and mismatch', (2, 1), check_case(case, root))
        require_contains("mismatch diagnostic shows expected value", "expected:", diagnostic.getvalue())
        require_contains("mismatch diagnostic shows oracle value", "ezdxf:", diagnostic.getvalue())
        require('unordered counts',
                True,
                equal_answer('count', 'LINE 1; ARC 2', 'ARC 2; LINE 1', 0, 0))
        require('literal text must be exact',
                True,
                not equal_answer('entity', 'TEXT value="A  B"', 'TEXT value="A B"', 1, 1))
        require('derived properties',
                True,
                equal_answer('entity', 'TEXT value="1" ~box=0,0;1,0', 'TEXT value="1"', 0, 0))
        require('relative tolerance', True, equal_answer('units', '100.01', '100', 0, 0.001))

        case.write_text('; oracle: ezdxf\nD = DXF source=properties\n'
                        f'? layers D -> {expected_layers}\n'
                        f'? linetypes D -> {expected_linetypes}\n'
                        f'? entity D 2F -> {expected_entity}\n'
                        '? aci 1 -> 255,0,0\n? aci 255 -> 255,255,255\n',
                        encoding="utf-8")
        require('all new oracle questions', (5, 0), check_case(case, root))
        case.write_text(case.read_text(encoding="utf-8")
                        .replace("color=1,2,3", "color=1,2,4")
                        .replace("pattern=3,-1,0,-1", "pattern=3,-2,0,-1")
                        .replace("off frozen", "frozen")
                        .replace("? aci 1 -> 255,0,0", "? aci 1 -> 0,0,0"),
                        encoding="utf-8")
        with redirect_stdout(io.StringIO()):
            require('new answer mismatches must fail', (5, 4), check_case(case, root))
        reversed_layers = "; ".join(reversed(answer_items(expected_layers)))
        require("unordered layer rows", True,
                equal_answer("layers", expected_layers, reversed_layers, 0, 0))
        require('extra table rows must fail',
                True,
                not equal_answer('layers', expected_layers, expected_layers + '; "extra" color=7', 0, 0))
        changed_description = expected_linetypes.replace("Dash;", "Dash ;")
        require("quoted semicolons and literal descriptions", False,
                equal_answer("linetypes", expected_linetypes, changed_description, 1, 1))
        require("linetype numeric tolerance", True,
                equal_answer("linetypes", '"A" pattern=3,-1 description=""',
                             '"A" pattern=3.001,-1 description=""', 0.01, 0))

        good = root / "good"
        good.mkdir()
        document = ezdxf.new("R2018")
        document.modelspace().add_line((0, 0), (10, 5))
        document.saveas(good / "output.dxf")
        with zipfile.ZipFile(good / "output.cadx", "w") as archive:
            archive.write(good / "output.dxf", "drawing.dxf")
        document = ezdxf.new("R2000")
        document.modelspace().add_text("perch\u00e9")
        document.saveas(good / "old.dxf")
        with zipfile.ZipFile(good / "old.cadx", "w") as archive:
            archive.write(good / "old.dxf", "drawing.dxf")
        require('DXF and embedded CADX audit', 0, audit_outputs([good]))
        bad = root / "bad"
        bad.mkdir()
        (bad / "broken.dxf").write_text("invalid\n", encoding="utf-8")
        with zipfile.ZipFile(bad / "broken.cadx", "w") as archive:
            archive.writestr("other.txt", "missing drawing")
        with redirect_stdout(io.StringIO()):
            require('invalid DXF and CADX must fail', 2, audit_outputs([bad]))
    if failures:
        print("\n".join(failures), file=sys.stderr)
        return 1
    print("Oracle self-test passed: probes, drawing settings, comparison, tolerances, "
          "classification and audit.")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cases", type=Path)
    parser.add_argument("sources", type=Path)
    parser.add_argument("--self-test", action="store_true",
                        help="also exercise handwritten probes and oracle checks in temporary files")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--print-only", action="store_true",
                      help="print public source answers, including after a failed verification")
    mode.add_argument("--check-only", action="store_true",
                      help="check declared cases and audit output, without printing source answers")
    parser.add_argument("--outputs", type=Path, action="append",
                        help="case output root; repeatable; default: build/ci/tests/verifica/casi*")
    args = parser.parse_args()
    if args.self_test and self_test():
        return 1
    source_entries = {source["name"]: source for source in sorgenti.leggi(args.cases.parent)}
    failures = 0
    if not args.check_only:
        print_standard_answers()
        failures += print_source_answers(args.sources, source_entries)
    if not args.print_only:
        cases = questions = 0
        for path in sorted(args.cases.rglob("domande.tgq")):
            try:
                if path.read_text(encoding="utf-8-sig").splitlines()[:1] != ["; oracle: ezdxf"]:
                    continue
                cases += 1
                checked, failed = check_case(path, args.sources, source_entries)
                questions += checked
                failures += failed
            except (OSError, ValueError, ezdxf.DXFError) as error:
                failures += 1
                print(f"{path}: {error}")
        print(f"Oracle: {cases} declared cases, {questions} checked questions.")
        if not cases:
            print("No declared oracle cases: nothing to compare.")
        outputs = args.outputs
        if outputs is None:
            repository = Path(__file__).resolve().parents[3]
            outputs = sorted((repository / "build/ci/tests/verifica").glob("casi*"))
        failures += audit_outputs(outputs)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
