#pragma once
#include <stdexcept>

namespace xml
{
// Базовая ошибка проекта.
class XmlError : public std::runtime_error
{
  public:
    using std::runtime_error::runtime_error;
};

// Ошибка открытия, чтения или настройки входа.
class InputError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Выходной поток отклонил данные.
class OutputError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Превышен бюджет документа или атрибутов.
class LimitError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Превышена допустимая вложенность.
class DepthError : public LimitError
{
  public:
    using LimitError::LimitError;
};

// Синтаксическая ошибка разметки.
class SyntaxError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Имена парных тегов различаются.
class TagError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Повторное имя атрибута.
class AttributeError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Некорректная ссылка на символ или сущность.
class EntityError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Недопустимая версия или положение декларации.
class DeclarationError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Секция CDATA осталась открытой.
class CDataError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Нарушена структура документа.
class StructureError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Неизвестная или несовместимая кодировка.
class EncodingError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Недопустимое содержимое комментария при записи.
class CommentError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Данные инструкции содержат её терминатор.
class InstructionError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Встречено объявление DTD вне поддерживаемого подмножества.
class DoctypeError : public XmlError
{
  public:
    using XmlError::XmlError;
};

// Некорректные аргументы программы.
class UsageError : public XmlError
{
  public:
    using XmlError::XmlError;
};
}