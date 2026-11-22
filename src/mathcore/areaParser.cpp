#include "visual_integrator/mathcore/areaParser.h"

namespace visual_integrator {

bool AreaParser::IsInside(double x, double y, double z)
{ 
    int countCond = conditions.size();
    for (int i = 0; i < countCond; i++)
    {
      double val = conditions[i].parsedCond.Evaluate(x, y, z);
      if (conditions[i].strict) {
        if (!(val < 0.0)) return false;
      } else {
        if (!(val <= 0.0)) return false;
      }
    }
    return true;
}


void AreaParser::ParseArea(const std::string& rawText) {
  conditions.clear();
  std::string token;
  size_t textlen = rawText.size();
  for (int i = 0; i <= textlen; i++)
  {
    // это надо чотбы не обязывать пользователя писать ';' после последнего неравенства
    char c = (i != textlen ? rawText[i] : '\n');
    
    if (c == '\n' || c == ';' || c == '&')
    {
      ProcessToken(token);
      token.clear();
    }
    else
    {
      token += c;
    }
  }
}

void AreaParser::ProcessToken(const std::string& rawtoken)
{
  if (rawtoken.find_first_not_of(" \t\r\n") == std::string::npos) return;
  const std::string oper[] = {"<=", ">=", "<", ">"};
  size_t pos = -1;
  std::string foundOper;
  // ищём знаки неравенства в строке
  for (int i = 0; i < 4; i++)
  {
    pos = rawtoken.find(oper[i]);
    if (pos != std::string::npos)
    {
      foundOper = oper[i];
      break;
    }
  }

  if (pos == std::string::npos)
  {
    throw std::invalid_argument("Нет знака неравенства в строке: " + rawtoken);
  }

  // находим выражения А и В
  std::string A = "";
  std::string B = "";
  for (size_t i = 0; i < rawtoken.size(); i++)
  {
    if (rawtoken[i] == '=' || rawtoken[i] == '<' || rawtoken[i] == '>') continue;

    if (i < pos) A += rawtoken[i];
    else B += rawtoken[i];
  }

  std::cout << A << " | " << B << std::endl;

  if (A.empty() || B.empty()) {
    throw std::invalid_argument("Неполное неравенство: " + rawtoken);
  }

  // формируем из A (<|>) B .=>. (A - B < 0 | B - A < 0)

  //deque выделяет память под новый Condition;
  //прямо по этому адресу запускается конструктор ParserFunc(),
  //который сразу привязывает mu::Parser к постоянным адресам &var_x, &var_y, &var_z;
  conditions.emplace_back();
  Condition& cond = conditions.back();
  std::string Expr;
  cond.strict = (foundOper == "<" || foundOper == ">");
  if (foundOper == "<" || foundOper == "<=") Expr = "(" + A + ") - (" + B + ")";
  else Expr = "(" + B + ") - (" + A + ")";

  // Создаём выражение из строки и сохраняем в список условий
  cond.parsedCond.ParseFunc(Expr);
}

}  // namespace visual_integrator