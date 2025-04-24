import { expect, test } from "@playwright/test";

const status = (page) => page.locator("#status");
const moves = (page) => page.locator("#moves li");

async function type(page, point) {
  await page.fill("#move-input", point);
  await page.press("#move-input", "Enter");
}

async function twoPlayers(page, { tournament = true } = {}) {
  await page.selectOption("select[name=opponent]", "0");
  if (!tournament) await page.uncheck("input[name=tournament]");
}

test.beforeEach(async ({ page }) => {
  await page.goto("/");
  await expect(status(page)).toHaveText("Your move. The first stone goes on K10.");
});

test("the bot answers a move", async ({ page }) => {
  await type(page, "K10");
  await expect(moves(page)).toHaveCount(2);
  await expect(status(page)).toHaveText(/^Your move/);
  await expect(moves(page).first()).toHaveText("K10");
});

test("clicking the centre of the board plays K10", async ({ page }) => {
  await twoPlayers(page);
  const box = await page.locator("#board").boundingBox();
  await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
  await expect(moves(page)).toHaveText(["K10"]);
  await expect(status(page)).toHaveText("White to move.");
});

test("illegal moves are explained", async ({ page }) => {
  await type(page, "A1");
  await expect(status(page)).toHaveText("The first stone goes on the centre point.");
  await type(page, "Z9");
  await expect(status(page)).toContainText("is not a point");
  await expect(moves(page)).toHaveCount(0);
});

test("undo takes back the bot's reply too", async ({ page }) => {
  await type(page, "K10");
  await expect(moves(page)).toHaveCount(2);
  await page.click("#undo");
  await expect(moves(page)).toHaveCount(0);
  await expect(status(page)).toHaveText("Move taken back.");
});

test("hint suggests a move", async ({ page }) => {
  await type(page, "K10");
  await expect(moves(page)).toHaveCount(2);
  await page.click("#hint");
  await expect(status(page)).toHaveText(/^Try [A-T]\d+\.$/);
});

test("a capture removes the pair and counts two stones", async ({ page }) => {
  await twoPlayers(page, { tournament: false });
  for (const point of ["A10", "B10", "T1", "C10", "D10"]) await type(page, point);
  await expect(page.locator("#captures-0")).toHaveText("2/10");
  await expect(moves(page).last()).toContainText("×2");
});

test("Keryo captures three stones", async ({ page }) => {
  await page.selectOption("select[name=variant]", "keryo");
  await twoPlayers(page, { tournament: false });
  for (const point of ["A10", "B10", "T1", "C10", "T2", "D10", "E10"]) await type(page, point);
  await expect(page.locator("#captures-0")).toHaveText("3/15");
});

test("a 13x13 board has its own centre and edges", async ({ page }) => {
  await page.selectOption("select[name=size]", "13");
  await expect(status(page)).toHaveText("Your move. The first stone goes on G7.");
  await type(page, "O1");
  await expect(status(page)).toContainText("is not a point");
  await type(page, "G7");
  await expect(moves(page)).toHaveCount(2);
});

test("five in a row wins and is counted in the results", async ({ page }) => {
  await page.evaluate(() => localStorage.clear());
  await page.setInputFiles("#load", {
    name: "almost.txt",
    mimeType: "text/plain",
    buffer: Buffer.from("pairbreaker 1\nrules free\nblack human\nwhite easy\nmoves C3 P15 D3 P17 E3 R15 F3 R17\n"),
  });
  await expect(status(page)).toHaveText("Loaded almost.txt.");
  await expect(page.locator("select[name=opponent]")).toHaveValue("1");
  await type(page, "G3");
  await expect(status(page)).toHaveText("You win with five in a row.");
  await expect(page.locator("#stats tr").first()).toHaveText(/Easy bot\s*1\s*0\s*0/);

  await page.reload();
  await expect(page.locator("#stats tr").first()).toHaveText(/Easy bot\s*1\s*0\s*0/);
  await page.click("#reset-stats");
  await expect(page.locator("#stats tr").first()).toHaveText(/Easy bot\s*0\s*0\s*0/);
});

test("a saved game loads back", async ({ page }) => {
  await twoPlayers(page);
  for (const point of ["K10", "L11", "N10"]) await type(page, point);
  const [download] = await Promise.all([page.waitForEvent("download"), page.click("#save")]);
  const text = await (await download.createReadStream()).toArray();
  const saved = Buffer.concat(text).toString();
  expect(saved).toContain("moves K10 L11 N10");

  await page.click("#new");
  await expect(moves(page)).toHaveCount(0);
  await page.setInputFiles("#load", { name: "game.txt", mimeType: "text/plain", buffer: Buffer.from(saved) });
  await expect(moves(page)).toHaveText(["K10", "L11", "N10"]);
});

test("a broken save file is rejected", async ({ page }) => {
  await page.setInputFiles("#load", { name: "bad.txt", mimeType: "text/plain", buffer: Buffer.from("chess 1\n") });
  await expect(status(page)).toHaveText("Cannot load bad.txt: line 1: not a Pairbreaker save file.");
});
