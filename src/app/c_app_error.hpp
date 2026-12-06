#pragma once
#ifndef CHECKER_APP_C_APP_ERROR_HPP
#define CHECKER_APP_C_APP_ERROR_HPP

#include <stdexcept>

namespace checker::app
{
    class CAppError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };
}

#endif
