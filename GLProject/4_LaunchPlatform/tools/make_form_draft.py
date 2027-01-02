"""
Builds a draft copy of form.docx with Baraa's AI-usage rows filled honestly.

It does NOT touch the original file.  Two cells are intentionally left as
yellow-highlighted placeholders that the student must replace after studying
the code and running the demo/tests (human effort and report verification).

Usage (from the workspace root, UTF-8 mode is required for Arabic):
    py -3.14 -X utf8 4_LaunchPlatform/tools/make_form_draft.py form.docx form_baraa_draft.docx
"""
import os
import sys
from copy import deepcopy

from docx import Document
from docx.enum.text import WD_COLOR_INDEX

W = '{http://schemas.openxmlformats.org/wordprocessingml/2006/main}'


def set_cell(cell, text, template_cell=None, highlight=False):
    """Replace a cell's text while keeping its bidi paragraph and run format."""
    p = cell.paragraphs[0]
    for extra in cell.paragraphs[1:]:
        extra._p.getparent().remove(extra._p)
    for r in list(p.runs):
        r._r.getparent().remove(r._r)
    run = p.add_run(text)
    if template_cell is not None and template_cell.paragraphs[0].runs:
        trpr = template_cell.paragraphs[0].runs[0]._r.rPr
        if trpr is not None:
            run._r.insert(0, deepcopy(trpr))
    rPr = run._r.get_or_add_rPr()
    if rPr.find(W + 'rtl') is None:
        rPr.append(rPr.makeelement(W + 'rtl', {}))
    if highlight:
        run.font.highlight_color = WD_COLOR_INDEX.YELLOW
    return run


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else 'form.docx'
    dst = sys.argv[2] if len(sys.argv) > 2 else 'form_baraa_draft.docx'
    d = Document(src)

    # ---------------- Table 1: code / OpenGL AI usage ----------------
    t1 = d.tables[1]
    row5 = t1.rows[5]
    tmpl = t1.rows[2]

    set_cell(row5.cells[1],
             'OpenCode — DeepSeek V4.1 Flash',
             tmpl.cells[1])
    set_cell(row5.cells[2],
             'مجلد 4_LaunchPlatform كاملاً: LaunchPlatform و Rocket و LaunchAnimation و AudioSystem، '
             'مع العرض التجريبي والاختبارات والأصول المولدة (خامات إجرائية + 13 ملف صوت WAV).',
             tmpl.cells[2])
    set_cell(row5.cells[3],
             'مراجعة متطلبات المشروع واقتراح الهيكلة، شرح الرياضيات (Sine Wave والدوران والإضاءة '
             'والتصادم)، توليد الهيكل الأساسي للكود والهندسة الإجرائية، مراجعة الأخطاء وتصحيحها، '
             'وكتابة اختبارات الوحدة.',
             tmpl.cells[3])
    set_cell(row5.cells[4],
             '[يُستبدل بعد المراجعة] أكتب هنا ما فهمته بنفسك + التعديلات التي أجريتها على الكود '
             '+ الاختبارات التي شغّلتها + الصور والعرض التي جهزتها.',
             tmpl.cells[4], highlight=True)

    # Row 6: integrating the module into the group project (marine_lab-main).
    new_tr1 = deepcopy(t1.rows[2]._tr)
    t1._tbl.append(new_tr1)
    row6 = t1.rows[-1]
    set_cell(row6.cells[0], '6', tmpl.cells[0])
    set_cell(row6.cells[1],
             'OpenCode — DeepSeek V4.1 Flash',
             tmpl.cells[1])
    set_cell(row6.cells[2],
             'دمج وحدة 4_LaunchPlatform داخل مشروع المجموعة marine_lab-main: Main.cpp، '
             'Integration.h/.cpp، LegacyGLBridge.h/.cpp، تعديلات Camera وCMakeLists.',
             tmpl.cells[2])
    set_cell(row6.cells[3],
             'تشخيص سبب عدم ظهور القسم/الصوت في المشروع (ملفات القسم كانت فارغة 0 بايت + سياق '
             'Core لا يدعم Fixed Function)، التحويل إلى Compatibility Profile، كتابة جسر مصفوفات '
             'وحفظ/استعادة حالة الرسم الحديث، إصلاح أخطاء CMake، تحديد موضع المنصة وإيجاد مجلد '
             'الأصوات، وجولة فحص تلقائية منتجة للصور.',
             tmpl.cells[3])
    set_cell(row6.cells[4],
             '[يُستبدل بعد المراجعة] أكتب هنا ما فهمته من آلية الدمج (Compatibility Profile + '
             'الجسر + ترتيب الرسم) + ما شغّلته وسمعته بنفسك + الصور التي اعتمدتها.',
             tmpl.cells[4], highlight=True)

    # ---------------- Table 2: textures / assets ----------------
    t2 = d.tables[2]
    new_tr = deepcopy(t2.rows[1]._tr)
    t2._tbl.append(new_tr)
    r4 = t2.rows[-1]
    set_cell(r4.cells[0], '4', tmpl.cells[0])
    set_cell(r4.cells[1],
             'مولّد أصوات Python (بمساعدة OpenCode — DeepSeek V4.1 Flash)',
             tmpl.cells[1])
    set_cell(r4.cells[2],
             '13 ملف WAV: 5 محيطات صوتية للمناطق + 8 مؤثرات تفاعلية (Console, Oxygen, Liftoff, ...).',
             tmpl.cells[2])
    set_cell(r4.cells[3],
             'أصوات محيطة تتغير حسب منطقة اللاعب ومؤثرات مرتبطة بالتفاعل (إطلاق، تعبئة أكسجين، سلّم، إنذار).',
             tmpl.cells[3])
    set_cell(r4.cells[4],
             'لا ينطبق (أصول صوتية مولدة برمجياً)؛ ضُبطت أسماء الملفات ومددها في AudioSystem. '
             'الخامات البصرية في هذا الجزء إجرائية بالكود وليست صوراً مولدة بالذكاء الاصطناعي.',
             tmpl.cells[4])

    # ---------------- Table 3: documentation ----------------
    t3 = d.tables[3]
    r1 = t3.rows[1]
    set_cell(r1.cells[0], '1', tmpl.cells[0])
    set_cell(r1.cells[1],
             'OpenCode — DeepSeek V4.1 Flash',
             tmpl.cells[1])
    set_cell(r1.cells[2],
             'توثيق وحدة 4_LaunchPlatform: README.md ودليل الفهم والمناقشة وشرح أوامر التشغيل والصور.',
             tmpl.cells[2])
    set_cell(r1.cells[3],
             'تنظيم الشرح النظري والمعادلات وخطوات التشغيل والاستعداد للمناقشة.',
             tmpl.cells[3])
    set_cell(r1.cells[4],
             '[يُستبدل بعد المراجعة] راجع الطالب الدليل وقارن كل فقرة بالكود الفعلي وشغّل الاختبارات '
             'والصور قبل اعتماده.',
             tmpl.cells[4], highlight=True)

    # Row 2: documentation of the integration into the group project.
    new_tr3 = deepcopy(t3.rows[1]._tr)
    t3._tbl.append(new_tr3)
    r2 = t3.rows[-1]
    set_cell(r2.cells[0], '2', tmpl.cells[0])
    set_cell(r2.cells[1],
             'OpenCode — DeepSeek V4.1 Flash',
             tmpl.cells[1])
    set_cell(r2.cells[2],
             'توثيق الدمج في المشروع: README_الدمج.md وdocs/الدمج/دليل_الدمج_والتشغيل.md '
             'وصور الجولة وسجل الفحص.',
             tmpl.cells[2])
    set_cell(r2.cells[3],
             'شرح خطوات الدمج والبناء والتشغيل ومفاتيح التحكم وأسئلة المناقشة المحتملة.',
             tmpl.cells[3])
    set_cell(r2.cells[4],
             '[يُستبدل بعد المراجعة] راجع الطالب دليل الدمج وقارنه بالكود الفعلي والصورة رقم 2 '
             '(المنصة من داخل المختبر) قبل اعتماده.',
             tmpl.cells[4], highlight=True)

    d.save(dst)
    print('saved', dst, os.path.getsize(dst))


if __name__ == '__main__':
    main()
