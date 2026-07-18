# Clockn' Cards: Rules & How to Play

Clockn' Cards is a strategic card-based mini-game originally featured in the *Sazh: Heads or Tails?* DLC for *Final Fantasy XIII-2*. It uses a deck of standard playing cards and a 13-position clock. Though not the most efficient way to clear the DLC, Clockn' Cards stands out as a unique and enjoyable game on its own.

---

## Game Setup

- **Deck**: Standard 52-card deck (no jokers)
- **Clock**: Circle with **13 numbered positions** (1 through 13 clockwise; 13 at the top center)
- **Clock Hand**: Starts at position **13**
- **Players**: 2–4 (this port supports up to 4; solo mode is you + 3 AI)

Each player is dealt **5 cards**.

One card is placed by the dealer/system to start the action; the clock hand moves forward by that card's value (e.g., Ace = 1, Jack = 11, Queen = 12, King = 13).

---

## Game Rounds

Each round consists of:

### 1. Card Selection

Players select **one denomination** from their hand (e.g., all 3s) and play any number of cards from that group.

### 2. Showdown

Determine the **High Card** among played cards:

- Higher card wins (King high)
- If a card **matches the current clock position**, it **trumps all others** except an Ace
- **Ace beats** both **King** and matching-position cards

Only **card value** matters — suits are ignored. Multiple of the same denomination does **not** beat a single higher one. Playing multiple cards only increases coins bound to that clock position.

### 3. Clock Movement

- The winner moves the clock hand by the **value** of their winning card — **clockwise or counterclockwise**
- If there is a **tie** for the High Card, the clock **does not move**
- If there are bound coins from a **previous round** on the landing spot, the winner may **clock out** (see below)

---

## Binding Coins

### 1. Bind Coins

- Each card played during the showdown binds **1 coin** to the clock position matching its rank (Ace → 1, King → 13)
- Example: playing two 3s adds **2 coins to position 3**
- Maximum **4 coins per position** (four cards per rank in the deck)

### 2. Charge the Clock

- If the clock **passes position 13**, it **charges** and bind payouts increase
- On a tie, the clock still **charges** even if it does not move (no winner → no clockout)

### 3. Clockout Check

If the **new clock position** contains bound coins from a **previous round**:

- The winner may **clock out** and **end the game**
- Payout is based on coins on that spot from prior rounds (not coins just placed this round)

**Important:** You cannot clock out if the only coins on the position were bound during the current round. Current-round coins appear on the board at the start of the next round's card selection.

---

## Wallets, Coins, and Payouts

Each player starts with **1,000 coins**.

### Card Play Costs

- **1 coin per card played**, deducted immediately from your wallet

### Clock Charges

- Each time the hand passes position 13, payouts increase
- Winnings come from **other players' wallets** — zero-sum, no house bank

### Bind Payout Table (examples)

| Bind Level | Charge 0 | Charge 1 | Charge 2 |
|------------|----------|----------|----------|
| 1 Coin     | 15       | 35       | 54       |
| 2 Coins    | 30       | 65       | 99       |
| 3 Coins    | 45       | 95       | 144      |
| 4 Coins    | 60       | 125      | 189      |

Payouts **reset** after a successful clockout.

Approximate growth formula: `New Payout = Previous + (15 × chargeLevel) + max(0, 5 - roundNumber)`

### Clockout Transfer

- Each other player loses **30 × multiplier (×1–×4)** from their wallet
- Clockout player gains opponent losses **plus all board-bound coins**

---

## End of Round / Game

- **No clockout:** Players are dealt back up to 5 cards; next round begins
- **Deck empty before clockout:** No winner; bindings and money reset
- **Bankruptcy:** A player at **0 coins** is out; game continues until clockout or all but one are bankrupt

---

## Strategy Tips

- Charge the clock early to raise payout potential
- Build binds on positions you can reach while blocking opponents
- Time clockouts — small payout now vs. waiting for a ×4 bind

---

## On-device controls (ESP32 CYD)

| Action | How |
|--------|-----|
| Select rank | Tap a card in your hand; tap same rank again to clear |
| Play cards | Select rank → **PLAY** |
| Choose direction | After winning, tap **CW** or **CCW** on overlay |
| Clock out | Tap **Yes** or **No** when prompted |
| View log | Round log panel (right side) |
