#include "crow_include/crow.h"
#include <iostream>
#include <sstream>
#include <fstream>
#include <sqlite3.h>
using namespace std;
using namespace crow;


//helper functions
void sendFile(response& res, const string& filename, const string& contentType)
{
	ifstream in(filename);
	if (in) {
		ostringstream contents;
		contents << in.rdbuf();
		in.close();
		res.set_header("Content-Type", contentType);
		res.write(contents.str());
	} else {
		res.code = 500;
		res.write("Not Found.");
	}
	res.end();
}


int main(){

    sqlite3* db = nullptr;

    if(sqlite3_open("database/attendence.db", &db) != SQLITE_OK){
        cerr << "could not open database : "<< sqlite3_errmsg(db) << "\n";
        sqlite3_close(db);
        return 1;
    }

    ifstream schemaFile("database/schema.sql");
    if(!schemaFile){
        cerr << " could not open databse/schema.sql" << "\n";
        sqlite3_close(db);
        return 1;
    }

    ostringstream schemaContents;
    schemaContents << schemaFile.rdbuf();
    char * errorMessage = nullptr;
    if (sqlite3_exec(db, schemaContents.str().c_str(), nullptr, nullptr, &errorMessage) != SQLITE_OK){
        cerr << " could not create database table:" << errorMessage << "\n";
        sqlite3_free(errorMessage);
        sqlite3_close(db);
        return 1;
    }

    crow::SimpleApp app;
    // load the welcome page and have links for attendees and admins
    CROW_ROUTE(app, "/")([]( response& res){
        sendFile(res, "public/index.html", "text/html");
        return;
    });

    // load the form and use the POST method to get the atttendee data as well saves data into a database
    CROW_ROUTE(app, "/check-in").methods(HTTPMethod::GET, HTTPMethod::POST)
    ([&]( request & req, response& res){
        if(req.method == HTTPMethod::GET){
            sendFile(res, "public/check-in.html", "text/html");    
            return;        
        }
        else{
            const auto form = req.get_body_params();
            const char* firstName = form.get("firstname");
            const char* lastName = form.get("lastname");
            const char* studentNumber = form.get("studentNumber");
            const char* email = form.get("email");

            if (firstName == nullptr || lastName == nullptr || studentNumber == nullptr || email == nullptr ||
                firstName[0] == '\0' || lastName[0] == '\0' || studentNumber[0] == '\0' || email[0] == '\0') {
                res.code = 400;
                res.write("Name, Student Number and Email are required.");
            } else {
                sqlite3_stmt* statement = nullptr;

                const char* sql = 
                "INSERT INTO attendees "
                "(first_name, last_name, student_number, email)"
                "values(?,?,?,?);";

                if(sqlite3_prepare_v2(db, sql, -1, &statement, nullptr) != SQLITE_OK){
                    cerr << "could not prepare check -in." << sqlite3_errmsg(db) << "\n";
                    res.code = 500;
                    res.write("could not save check-in.");
                }else{
                    sqlite3_bind_text(statement, 1, firstName, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(statement, 2, lastName, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(statement, 3, studentNumber, -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(statement, 4, email, -1, SQLITE_TRANSIENT);
                    if(sqlite3_step(statement) == SQLITE_DONE){
                        res.write("check-in sucessfull. Thank you for  Attending.");
                    }else{
                        res.code =500;
                        res.write("could not save check-in.");   
                    }
                    sqlite3_finalize(statement);
                }
            }

        res.end();
        }       
        
    });


    // loads the login page and helps admins get the full attendence sheet 
    CROW_ROUTE(app, "/login").methods(HTTPMethod::GET, HTTPMethod::POST)
    ([&]( request& req, response& res){
        if(req.method == HTTPMethod::GET){
            sendFile(res, "public/login.html", "Text/Html");
            return;
        }     

        const auto form = req.get_body_params();
        const char* inputUsername = form.get("username");
        const char* inputPassword = form.get("password");

        const char* userName = "admin";
        const char* password = "CCSA@123";

        if(inputUsername == nullptr || inputPassword == nullptr || inputUsername[0] == '\0' || inputPassword[0] == '\0'){
            res.code = 400;
            res.write("username and password are required.");
        }else if(string(inputUsername) != userName || string(inputPassword) != password){
            res.code = 401;
            res.write("username or password is incorrect.");
        }else{
            res.write("Login accepted.");
        }

        res.end();
    });

    CROW_ROUTE(app, "/health")([]{
        crow::json::wvalue response;
        response["status"] = "ok";
        return response;

    });


    app.port(27000).multithreaded().run();
    return 0;
    
}
