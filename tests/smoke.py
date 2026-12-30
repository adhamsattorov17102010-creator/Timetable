"""Check the two front ends with disposable offline profiles."""
from functionality import add, click, info, launch, load, phone, sync_playwright


def main():
    with sync_playwright() as runner:
        browser = launch(runner)
        try:
            page = load(browser, "public", "html")
            assert info(page)[3] == 0
            assert page.evaluate("listExams(getExamSet()).length") == 0
            click(page, "#toggleTools")
            click(page, "#pinTools")
            add(page, "Test lesson", False, "17:00")
            page.reload()
            page.locator('td[data-event][data-start="14:00"][data-end="15:30"]').wait_for()
            assert info(page)[2:4] == ["pinned", 1]
            assert not page.errors
            page.close()
            print("Browser timetable, custom time and persistence OK")
            phone(browser, "public")
        finally:
            browser.close()


if __name__ == "__main__":
    main()
