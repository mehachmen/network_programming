#pragma once

// Общие для клиента и сервера определения игры "Камень-ножницы-бумага".
//
// Протокол обмена (текстовый, по TCP):
//   клиент -> сервер: один символ жеста: 'R' (камень), 'S' (ножницы), 'P' (бумага)
//   сервер -> клиент: строка с состоянием игрока: "WIN", "LOSE", "DRAW"
//                     или "ERROR", если игра не состоялась

#include <optional>
#include <string>

enum class Gesture { Rock, Scissors, Paper };
enum class Outcome { Win, Lose, Draw };

// Символ -> жест (регистр не важен). Неизвестный символ - пустой результат
inline std::optional<Gesture> parseGesture(char c)
{
    switch (c)
    {
    case 'R': case 'r': return Gesture::Rock;
    case 'S': case 's': return Gesture::Scissors;
    case 'P': case 'p': return Gesture::Paper;
    default:            return std::nullopt;
    }
}

// Жест -> символ для передачи по сети
inline char toChar(Gesture g)
{
    switch (g)
    {
    case Gesture::Rock:     return 'R';
    case Gesture::Scissors: return 'S';
    default:                return 'P';
    }
}

inline std::string toName(Gesture g)
{
    switch (g)
    {
    case Gesture::Rock:     return "Rock";
    case Gesture::Scissors: return "Scissors";
    default:                return "Paper";
    }
}

// Результат игры с точки зрения игрока, выбравшего mine, против other
inline Outcome judge(Gesture mine, Gesture other)
{
    if (mine == other)
    {
        return Outcome::Draw;
    }
    // Камень бьет ножницы, ножницы бьют бумагу, бумага бьет камень
    bool wins = (mine == Gesture::Rock && other == Gesture::Scissors)
             || (mine == Gesture::Scissors && other == Gesture::Paper)
             || (mine == Gesture::Paper && other == Gesture::Rock);
    return wins ? Outcome::Win : Outcome::Lose;
}

inline std::string toString(Outcome o)
{
    switch (o)
    {
    case Outcome::Win:  return "WIN";
    case Outcome::Lose: return "LOSE";
    default:            return "DRAW";
    }
}
